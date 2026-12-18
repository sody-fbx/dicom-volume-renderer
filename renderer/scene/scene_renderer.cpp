#include "scene/scene_renderer.h"

#include "gl/framebuffer.h"
#include "scene/primitives.h"
#include "scene/view.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <utility>

// 점광원 궤도 : 장면 중심을 반지름 3, 높이 1.5에서 돎
constexpr float LIGHT_ORBIT_RADIUS = 3.0f;
constexpr float LIGHT_ORBIT_HEIGHT = 1.5f;

// 램프 크기 : 광원 위치에 그리는 작은 큐브의 한 변
constexpr float LAMP_SCALE = 0.15f;

// 격자 반복 수 : 구의 u(경도)는 둘레, v(위도)는 반 바퀴라 u를 2배로 반복해야 칸이 정사각형에 가까움
const glm::vec2 SPHERE_TEX_SCALE(8.0f, 4.0f);

// 재질 : 큐브(아틀라스 색 그대로), 구(주황), 타원체(청록)
const Material CUBE_MATERIAL{ glm::vec3(1.0f), glm::vec3(0.3f), 32.0f };
const Material SPHERE_MATERIAL{ glm::vec3(0.85f, 0.42f, 0.32f), glm::vec3(0.6f), 64.0f };
const Material ELLIPSOID_MATERIAL{ glm::vec3(0.30f, 0.65f, 0.72f), glm::vec3(0.6f), 64.0f };

// 타원체 모델 행렬 : 오른쪽으로 옮기고, z축으로 35도 기울이고, y로 길게 비균등 스케일
static glm::mat4 MakeEllipsoidModel()
{
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(2.2f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(35.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::scale(model, glm::vec3(0.6f, 1.8f, 0.6f));
}

// 물체 배치 : 왼쪽 큐브, 가운데 구, 오른쪽 타원체
const glm::mat4 CUBE_MODEL = glm::translate(glm::mat4(1.0f), glm::vec3(-2.2f, 0.0f, 0.0f));
const glm::mat4 SPHERE_MODEL = glm::scale(glm::mat4(1.0f), glm::vec3(1.2f));
const glm::mat4 ELLIPSOID_MODEL = MakeEllipsoidModel();

std::optional<SceneRenderer> SceneRenderer::Create(const std::filesystem::path& resourceDir)
{
    // 셰이더 로딩 : 조명을 받는 물체용, 램프용, 후처리용
    const std::filesystem::path shaderDir = resourceDir / "shaders";
    std::optional<Shader> lighting = Shader::Load(shaderDir / "lighting.vs", shaderDir / "lighting.fs");
    std::optional<Shader> lamp = Shader::Load(shaderDir / "light_cube.vs", shaderDir / "light_cube.fs");
    std::optional<Shader> post = Shader::Load(shaderDir / "screen_quad.vs", shaderDir / "post_process.fs");

    // 텍스처 로딩 : 아틀라스는 옆 칸을 읽지 않도록 CLAMP_TO_EDGE, 격자는 반복해서 깔도록 REPEAT
    const std::filesystem::path textureDir = resourceDir / "textures";
    std::optional<Texture> atlas = Texture::Load(textureDir / "orientation_atlas.png", GL_CLAMP_TO_EDGE);
    std::optional<Texture> grid = Texture::Load(textureDir / "grid.png", GL_REPEAT);

    // 실패 처리 : 하나라도 없으면 nullopt. 이미 만든 GL 객체는 optional이 이 함수를 나가며 파괴함
    if (!lighting || !lamp || !post || !atlas || !grid)
        return std::nullopt;

    // 샘플러 유닛 연결 : 조명 셰이더의 material.diffuse와 후처리 셰이더의 screenTexture는 항상 0번 유닛
    lighting->Use();
    lighting->SetInt("material.diffuse", 0);
    post->Use();
    post->SetInt("screenTexture", 0);

    // 셰이더 해제 : 현재 프로그램을 비워 다음 GL 호출에 상태를 남기지 않음
    glUseProgram(0);

    // 메시 생성 : 방향 큐브(평면 법선), UV 구(매끈한 법선), 후처리용 화면 사각형. 타원체와 램프는 큐브, 구를 변환해서 씀
    return SceneRenderer(std::move(*lighting), std::move(*lamp), std::move(*post), std::move(*atlas),
                         std::move(*grid), Mesh(CreateOrientationCube()), Mesh(CreateUvSphere(0.5f, 64, 32)),
                         Mesh(CreateScreenQuad()));
}

SceneRenderer::SceneRenderer(Shader lighting, Shader lamp, Shader post, Texture atlas, Texture grid, Mesh cube,
                             Mesh sphere, Mesh quad)
    : lightingShader(std::move(lighting)), lampShader(std::move(lamp)), postShader(std::move(post)),
      atlasTexture(std::move(atlas)), gridTexture(std::move(grid)), cubeMesh(std::move(cube)),
      sphereMesh(std::move(sphere)), quadMesh(std::move(quad))
{
}

void SceneRenderer::Update(float deltaTime)
{
    if (!settings.LightPaused)
        lightAngle += settings.LightOrbitSpeed * deltaTime;
}

void SceneRenderer::Render(const View& view) const
{
    // 장면 패스 : 장면 FBO를 그리기 대상으로 지정하고 물체를 그림
    view.GetSceneFramebuffer().Bind();
    DrawScene(view);

    // 후처리 패스 : 효과가 있을 때만 장면 텍스처를 읽어 후처리 FBO에 그림
    if (view.GetPostEffect() != PostEffect::NONE)
    {
        view.GetPostFramebuffer().Bind();
        DrawPostProcess(view);
    }

    // 상태 복귀 : 셰이더를 끄고, 뷰어(ImGui)가 창에 그릴 수 있게 기본 프레임버퍼로 되돌림
    glUseProgram(0);
    Framebuffer::BindDefault();
}

Light SceneRenderer::MakeLight(const View& view) const
{
    // 광원 구성 : 점광원은 장면 중심을 돌고, 헤드라이트는 이 뷰의 카메라 시선 방향으로 비춤
    Light light;
    light.Type = settings.LightSource;
    light.Position = glm::vec3(LIGHT_ORBIT_RADIUS * std::cos(lightAngle), LIGHT_ORBIT_HEIGHT,
                               LIGHT_ORBIT_RADIUS * std::sin(lightAngle));
    light.Direction = view.GetCameraFront();
    light.Ambient = glm::vec3(settings.AmbientStrength);
    light.Diffuse = glm::vec3(settings.DiffuseStrength);
    light.Specular = glm::vec3(settings.SpecularStrength);
    return light;
}

void SceneRenderer::DrawScene(const View& view) const
{
    // 화면 지우기 : 색과 깊이를 매 프레임 지움
    glEnable(GL_DEPTH_TEST);
    glClearColor(settings.ClearColor.r, settings.ClearColor.g, settings.ClearColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glPolygonMode(GL_FRONT_AND_BACK, settings.Wireframe ? GL_LINE : GL_FILL);

    const glm::mat4 viewMatrix = view.GetViewMatrix();
    const glm::mat4 projection = view.GetProjectionMatrix();
    const Light light = MakeLight(view);

    // 조명 셰이더 공통 유니폼 : 뷰마다 한 번
    lightingShader.Use();
    lightingShader.SetMat4("view", viewMatrix);
    lightingShader.SetMat4("projection", projection);
    lightingShader.SetVec3("viewPos", view.GetCameraPosition());
    lightingShader.SetBool("blinn", settings.Shading == ShadingModel::BLINN_PHONG);
    lightingShader.SetVec3("componentMask", glm::vec3(settings.ShowAmbient ? 1.0f : 0.0f,
                                                      settings.ShowDiffuse ? 1.0f : 0.0f,
                                                      settings.ShowSpecular ? 1.0f : 0.0f));
    lightingShader.SetBool("showNormals", settings.ShowNormals);
    ApplyLight(lightingShader, light);

    // 물체 그리기 : 물체마다 모델 행렬, 법선 행렬, 재질, 텍스처를 바꿔서 그림
    const auto drawObject = [&](const Mesh& mesh, const Texture& diffuseMap, const glm::mat4& model,
                                const Material& material, const glm::vec2& texCoordScale)
    {
        lightingShader.SetMat4("model", model);
        lightingShader.SetMat3("normalMatrix", settings.UseNormalMatrix ? MakeNormalMatrix(model) : glm::mat3(model));
        lightingShader.SetVec2("texCoordScale", texCoordScale);
        ApplyMaterial(lightingShader, material);
        diffuseMap.Bind(0);
        mesh.Draw();
    };
    drawObject(cubeMesh, atlasTexture, CUBE_MODEL, CUBE_MATERIAL, glm::vec2(1.0f));
    drawObject(sphereMesh, gridTexture, SPHERE_MODEL, SPHERE_MATERIAL, SPHERE_TEX_SCALE);
    drawObject(sphereMesh, gridTexture, ELLIPSOID_MODEL, ELLIPSOID_MATERIAL, SPHERE_TEX_SCALE);

    // 램프 그리기 : 점광원일 때만 광원 위치에 작은 큐브를 빛 색으로 그림
    if (light.Type == LightType::POINT)
    {
        glm::mat4 lampModel = glm::translate(glm::mat4(1.0f), light.Position);
        lampModel = glm::scale(lampModel, glm::vec3(LAMP_SCALE));
        lampShader.Use();
        lampShader.SetMat4("model", lampModel);
        lampShader.SetMat4("view", viewMatrix);
        lampShader.SetMat4("projection", projection);
        lampShader.SetVec3("lightColor", glm::vec3(1.0f));
        cubeMesh.Draw();
    }

    // 채우기 모드 복구 : 와이어프레임이 후처리 사각형이나 뷰어 UI에 번지지 않게 되돌림
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void SceneRenderer::DrawPostProcess(const View& view) const
{
    // 깊이 테스트 끄기 : 화면 사각형 하나만 그리므로 깊이 비교가 필요 없음
    glDisable(GL_DEPTH_TEST);

    // 장면 텍스처를 읽어 효과 적용 : 0번 유닛에 장면 FBO의 색 텍스처를 꽂고 사각형을 그림
    postShader.Use();
    postShader.SetInt("effect", static_cast<int>(view.GetPostEffect()));
    view.GetSceneFramebuffer().BindColorTexture(0);
    quadMesh.Draw();

    glEnable(GL_DEPTH_TEST);
}
