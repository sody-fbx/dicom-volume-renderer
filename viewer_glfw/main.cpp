#include "gl/debug_output.h"
#include "gl/mesh.h"
#include "gl/screenshot.h"
#include "gl/shader.h"
#include "gl/texture.h"
#include "scene/camera.h"
#include "scene/light.h"
#include "scene/orbit_camera.h"
#include "scene/primitives.h"
#include "scene/projection.h"

#include <glad/gl.h>

// GLFW include : GLFW가 GL 헤더를 include X, GLAD가 GL 선언을 전부 제공
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

// 최초 창 크기 설정
constexpr int SCR_WIDTH = 1280;
constexpr int SCR_HEIGHT = 720;

// 리소스 경로 : CMake가 넘긴 절대 경로
const std::filesystem::path RESOURCE_DIR = std::filesystem::path{ DVR_RESOURCE_DIR }.make_preferred();
const std::filesystem::path CAPTURE_DIR = std::filesystem::path{ DVR_CAPTURE_DIR }.make_preferred();

// 투영 범위
constexpr float NEAR_PLANE = 0.1f;          // near 평면(월드 단위)
constexpr float FAR_PLANE = 100.0f;         // far 평면(월드 단위)
constexpr float FPS_ORTHO_FOCUS = 6.0f;     // FPS 모드에서 직교 투영 크기를 맞출 깊이

// 카메라 시작 위치 : 물체 세 개(x = -2.2, 0, 2.2)가 한 화면에 들어오는 거리
constexpr float ORBIT_START_DISTANCE = 7.0f;
const glm::vec3 FPS_START_POSITION(0.0f, 0.5f, 7.0f);

// 점광원 궤도 : 장면 중심을 반지름 3, 높이 1.5에서 초당 0.6라디안으로 돎
constexpr float LIGHT_ORBIT_RADIUS = 3.0f;
constexpr float LIGHT_ORBIT_HEIGHT = 1.5f;
constexpr float LIGHT_ORBIT_SPEED = 0.6f;

// 카메라 모드
enum class CameraMode
{
    FPS,        // WASD + 마우스 시선
    ORBIT       // 드래그 회전·이동, 휠 줌
};

// 카메라 상태 : 두 카메라를 모두 만들어 두고 C키로 어느 쪽을 쓸지 고름
Camera camera{ FPS_START_POSITION };
OrbitCamera orbitCamera{ glm::vec3(0.0f), ORBIT_START_DISTANCE };
CameraMode cameraMode = CameraMode::ORBIT;
ProjectionMode projectionMode = ProjectionMode::PERSPECTIVE;

// 마우스 상태 : 직전 커서 위치. firstMouse는 첫 이벤트에서 큰 오프셋이 튀는 것을 막음
bool firstMouse = true;
double lastX = SCR_WIDTH / 2.0;
double lastY = SCR_HEIGHT / 2.0;

// 프레임 시간 : 이번 프레임과 지난 프레임 사이 시간(초)
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// 키 입력 상태 : key_callback이 바꾸고 렌더 루프가 읽는 값
bool screenshotRequested = false;
bool wireframe = false;
bool drawWithoutVAOTest = false;

// 조명 상태 : L(광원 종류), B(셰이딩 모델), N(법선 행렬), V(법선 표시), Space(광원 멈춤), 2/3/4(성분 끄고 켜기)
LightType lightType = LightType::POINT;             // 광원 종류
ShadingModel shadingModel = ShadingModel::PHONG;    // 셰이딩 모델
bool useNormalMatrix = true;                        // 법선 행렬 사용 여부
bool showNormals = false;                           // 법선 표시 여부
bool lightPaused = false;                           // 광원 일시 정지 여부
float lightAngle = 0.0f;                            // 광원 각도
glm::vec3 componentMask(1.0f);                      // 성분 마스크

// 프레임버퍼 크기
struct FramebufferSize
{
    int Width;      // 픽셀 단위 너비
    int Height;     // 픽셀 단위 높이
};

// 프레임버퍼 크기 조회 : 출력 인자 두 개 대신 구조체 하나로 반환
FramebufferSize GetFramebufferSize(GLFWwindow* window)
{
    FramebufferSize size{ 0, 0 };
    glfwGetFramebufferSize(window, &size.Width, &size.Height);
    return size;
}

// 창 제목 갱신 : 카메라 모드, 투영, 광원, 셰이딩 모델, 법선 행렬 사용 여부를 제목줄에 표시
void UpdateWindowTitle(GLFWwindow* window)
{
    const std::string title = std::string("DicomVolumeRenderer - stage 02 | ") +
                              (cameraMode == CameraMode::ORBIT ? "Orbit" : "FPS") + " | " +
                              (projectionMode == ProjectionMode::PERSPECTIVE ? "Perspective" : "Orthographic") + " | " +
                              (lightType == LightType::POINT ? "Point light" : "Headlight") + " | " +
                              (shadingModel == ShadingModel::PHONG ? "Phong" : "Blinn-Phong") + " | " +
                              (useNormalMatrix ? "Normal matrix ON" : "Normal matrix OFF (wrong)") +
                              (showNormals ? " | Normals view" : "");
    glfwSetWindowTitle(window, title.c_str());
}

// 카메라 모드 적용 : FPS는 커서를 숨기고 창에 가둠, 궤도는 커서를 보이게 함
void ApplyCameraMode(GLFWwindow* window)
{
    if (cameraMode == CameraMode::FPS)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        if (glfwRawMouseMotionSupported())
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }
    else
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    firstMouse = true;
    UpdateWindowTitle(window);
}

// 연속 입력 처리 : 매 프레임 키 상태를 확인 (누르고 있는 동안 계속 반응)
void ProcessInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // FPS 이동 : WASD를 카메라 이동 명령으로 바꿈
    if (cameraMode == CameraMode::FPS)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::RIGHT, deltaTime);
    }
}

// 단발 입력 처리 : 키를 누른 순간에 한 번만 반응
void key_callback(GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
{
    if (action != GLFW_PRESS)
        return;

    switch (key)
    {
    case GLFW_KEY_F12: screenshotRequested = true; break;
    case GLFW_KEY_1: wireframe = !wireframe; break;
    case GLFW_KEY_F2: drawWithoutVAOTest = true; break;
    case GLFW_KEY_C:
        cameraMode = (cameraMode == CameraMode::ORBIT) ? CameraMode::FPS : CameraMode::ORBIT;
        ApplyCameraMode(window);
        break;
    case GLFW_KEY_P:
        projectionMode = (projectionMode == ProjectionMode::PERSPECTIVE) ? ProjectionMode::ORTHOGRAPHIC
                                                                         : ProjectionMode::PERSPECTIVE;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_R:
        // 카메라 초기화 : 현재 모드의 카메라만 처음 상태로 되돌림
        if (cameraMode == CameraMode::ORBIT)
            orbitCamera.Reset();
        else
            camera = Camera(FPS_START_POSITION);
        break;
    case GLFW_KEY_L:
        // 광원 전환 : 궤도를 도는 점광원 <-> 카메라 시선 방향의 방향광(헤드라이트)
        lightType = (lightType == LightType::POINT) ? LightType::DIRECTIONAL : LightType::POINT;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_B:
        shadingModel = (shadingModel == ShadingModel::PHONG) ? ShadingModel::BLINN_PHONG : ShadingModel::PHONG;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_N:
        // 법선 행렬 비교 : OFF이면 일부러 틀린 방식(mat3(model))으로 법선을 변환
        useNormalMatrix = !useNormalMatrix;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_V:
        showNormals = !showNormals;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_SPACE: lightPaused = !lightPaused; break;
    // 조명 성분 끄고 켜기 : 2 = ambient, 3 = diffuse, 4 = specular
    case GLFW_KEY_2: componentMask.x = 1.0f - componentMask.x; break;
    case GLFW_KEY_3: componentMask.y = 1.0f - componentMask.y; break;
    case GLFW_KEY_4: componentMask.z = 1.0f - componentMask.z; break;
    default: break;
    }
}

// 커서 이동 처리 : 직전 위치와의 차이를 현재 카메라 명령으로 바꿈
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    if (firstMouse)
    {
        lastX = xposIn;
        lastY = yposIn;
        firstMouse = false;
        return;
    }
    const float dx = static_cast<float>(xposIn - lastX);
    const float dy = static_cast<float>(yposIn - lastY);
    lastX = xposIn;
    lastY = yposIn;

    if (cameraMode == CameraMode::FPS)
    {
        // FPS 시선 : 위로 움직이면 위를 보도록 y 부호를 뒤집음(창 좌표 y는 아래로 증가)
        camera.ProcessMouseMovement(dx, -dy);
        return;
    }

    // 궤도 조작 : 왼쪽 버튼 드래그 = 회전, 오른쪽/가운데 버튼 드래그 = 이동(pan)
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        orbitCamera.Rotate(dx, dy);
    }
    else if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS ||
             glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS)
    {
        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(window, &windowWidth, &windowHeight);
        orbitCamera.Pan(dx, dy, static_cast<float>(windowHeight));
    }
}

// 휠 처리
void scroll_callback([[maybe_unused]] GLFWwindow* window, [[maybe_unused]] double xoffset, double yoffset)
{
    if (cameraMode == CameraMode::FPS)
        camera.ProcessMouseScroll(static_cast<float>(yoffset));         // 시야각
    else
        orbitCamera.Zoom(std::pow(1.1f, static_cast<float>(yoffset)));  // 거리(1칸에 1.1배)
}

// 뷰포트 갱신 : 프레임버퍼 크기가 바뀌면 뷰포트를 맞춤
void framebuffer_size_callback([[maybe_unused]] GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main()
{
    // GLFW 초기화와 컨텍스트 힌트 : OpenGL 3.3 Core Profile 컨텍스트를 요청
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // 깊이 버퍼 요청 : 기본 프레임버퍼에 24비트 깊이 버퍼를 붙임
    glfwWindowHint(GLFW_DEPTH_BITS, 24);

    // Debug Context 요청 : Debug 빌드에서만
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    // 창 생성 : 창과 GL Context를 만들고 현재 스레드의 컨텍스트로 지정
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "DicomVolumeRenderer - stage 02", nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window (OpenGL 3.3 Core)\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    ApplyCameraMode(window);

    // 수직 동기화 : SwapBuffers를 모니터 주사율에 고정. 0 : OFF, 1 : ON. (2 이상은 모니터가 지원하면 2프레임마다 교환)
    glfwSwapInterval(1);

    // GL 함수 로딩 : glad2로 GL 3.3 함수 포인터를 가져옴
    const int glVersion = gladLoadGL(glfwGetProcAddress);
    if (glVersion == 0)
    {
        std::cerr << "Failed to initialize GLAD\n";
        glfwTerminate();
        return -1;
    }
    std::cout << "GL_VENDOR   : " << glGetString(GL_VENDOR) << '\n'
              << "GL_RENDERER : " << glGetString(GL_RENDERER) << '\n'
              << "GL_VERSION  : " << glGetString(GL_VERSION) << '\n'
              << "GLSL        : " << glGetString(GL_SHADING_LANGUAGE_VERSION) << '\n';

    // Debug 출력 켜기 : Debug 컨텍스트이면 KHR_debug 콜백을 등록
    EnableDebugOutput();

    // 깊이 테스트 : 가까운 면이 먼 면을 가리도록 프래그먼트마다 깊이를 비교
    glEnable(GL_DEPTH_TEST);

    // 셰이더 로딩 : 조명을 받는 물체용(lighting), 램프용(light_cube)
    std::optional<Shader> lightingShader = Shader::Load(RESOURCE_DIR / "shaders" / "lighting.vs",
                                                        RESOURCE_DIR / "shaders" / "lighting.fs");
    std::optional<Shader> lampShader = Shader::Load(RESOURCE_DIR / "shaders" / "light_cube.vs",
                                                    RESOURCE_DIR / "shaders" / "light_cube.fs");
    // 텍스처 로딩 : 아틀라스는 옆 칸을 읽지 않도록 CLAMP_TO_EDGE, 격자는 반복해서 깔도록 REPEAT
    std::optional<Texture> atlasTexture = Texture::Load(RESOURCE_DIR / "textures" / "orientation_atlas.png",
                                                        GL_CLAMP_TO_EDGE);
    std::optional<Texture> gridTexture = Texture::Load(RESOURCE_DIR / "textures" / "grid.png", GL_REPEAT);
    if (!lightingShader || !lampShader || !atlasTexture || !gridTexture)
    {
        lightingShader.reset();
        lampShader.reset();
        atlasTexture.reset();
        gridTexture.reset();
        glfwTerminate();
        return -1;
    }

    // 메시 생성 : 방향 큐브(평면 법선)와 UV 구(매끈한 법선). 타원체와 램프는 이 둘을 변환해서 사용
    std::optional<Mesh> cubeMesh = Mesh(CreateOrientationCube());
    std::optional<Mesh> sphereMesh = Mesh(CreateUvSphere(0.5f, 64, 32));

    // 샘플러 연결 : material.diffuse는 항상 0번 유닛. 물체마다 0번 유닛에 꽂는 텍스처만 바꿈
    atlasTexture->Bind(0);
    lightingShader->Use();
    lightingShader->SetInt("material.diffuse", 0);

    // 물체 배치와 재질
    const glm::mat4 cubeModel = glm::translate(glm::mat4(1.0f), glm::vec3(-2.2f, 0.0f, 0.0f));
    const glm::mat4 sphereModel = glm::scale(glm::mat4(1.0f), glm::vec3(1.2f));
    glm::mat4 ellipsoidModel = glm::translate(glm::mat4(1.0f), glm::vec3(2.2f, 0.0f, 0.0f));
    ellipsoidModel = glm::rotate(ellipsoidModel, glm::radians(35.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    ellipsoidModel = glm::scale(ellipsoidModel, glm::vec3(0.6f, 1.8f, 0.6f));

    const Material cubeMaterial{ glm::vec3(1.0f), glm::vec3(0.3f), 32.0f };
    const Material sphereMaterial{ glm::vec3(0.85f, 0.42f, 0.32f), glm::vec3(0.6f), 64.0f };
    const Material ellipsoidMaterial{ glm::vec3(0.30f, 0.65f, 0.72f), glm::vec3(0.6f), 64.0f };
    // 격자 반복 수 : 구의 u(경도)는 둘레, v(위도)는 반 바퀴라 u를 2배로 반복해야 칸이 정사각형에 가까움
    const glm::vec2 sphereTexScale(8.0f, 4.0f);

    std::cout << "Keys: C camera mode (orbit/FPS) | P projection | R reset current camera\n"
              << "      Orbit: LMB drag rotate, RMB/MMB drag pan, wheel zoom | FPS: WASD move, mouse to look around (cursor hidden), wheel fov\n"
              << "      L point light/headlight | B Phong/Blinn-Phong | N normal matrix on/off | V show normals | Space pause light\n"
              << "      2/3/4 toggle ambient/diffuse/specular | F12 screenshot | 1 wireframe | F2 draw-without-VAO test | ESC quit\n";

    // 렌더 루프 : 입력 - 그리기 - (스크린샷) - 버퍼 교환 - 이벤트 처리
    while (!glfwWindowShouldClose(window))
    {
        // 프레임 시간 계산 : ProcessInput의 이동 속도와 광원 궤도에 쓰임
        const float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // 최소화 처리 : 프레임버퍼 크기가 0이면 그리지 않고 이벤트를 기다림
        const auto [fbWidth, fbHeight] = GetFramebufferSize(window);
        if (fbWidth == 0 || fbHeight == 0)
        {
            glfwWaitEvents();
            continue;
        }

        ProcessInput(window);

        // 화면 지우기 : 색과 함께 깊이 버퍼도 매 프레임 지움
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 채우기 모드 : 1번 키로 와이어프레임을 켜고 끔
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

        // 뷰/투영 행렬과 카메라 위치, 시선 : 현재 카메라에서 가져옴
        const bool orbit = (cameraMode == CameraMode::ORBIT);
        const glm::mat4 view = orbit ? orbitCamera.GetViewMatrix() : camera.GetViewMatrix();
        const glm::vec3 cameraPos = orbit ? orbitCamera.GetPosition() : camera.GetPosition();
        const glm::vec3 cameraFront = orbit ? glm::normalize(orbitCamera.GetTarget() - orbitCamera.GetPosition())
                                            : camera.GetFront();
        const float fov = orbit ? orbitCamera.GetFov() : camera.GetZoom();
        const float focusDistance = orbit ? orbitCamera.GetDistance() : FPS_ORTHO_FOCUS;
        const float aspect = static_cast<float>(fbWidth) / static_cast<float>(fbHeight);
        const glm::mat4 projection = MakeProjection(projectionMode, fov, aspect, focusDistance, NEAR_PLANE, FAR_PLANE);

        // 광원 갱신 : 점광원은 장면 중심을 돌고, 헤드라이트는 카메라 시선 방향으로 비춤
        if (!lightPaused)
            lightAngle += LIGHT_ORBIT_SPEED * deltaTime;
        Light light;
        light.Type = lightType;
        light.Position = glm::vec3(LIGHT_ORBIT_RADIUS * std::cos(lightAngle), LIGHT_ORBIT_HEIGHT,
                                   LIGHT_ORBIT_RADIUS * std::sin(lightAngle));
        light.Direction = cameraFront;

        // 조명 셰이더 공통 유니폼 : 프레임마다 한 번
        lightingShader->Use();
        lightingShader->SetMat4("view", view);
        lightingShader->SetMat4("projection", projection);
        lightingShader->SetVec3("viewPos", cameraPos);
        lightingShader->SetBool("blinn", shadingModel == ShadingModel::BLINN_PHONG);
        lightingShader->SetVec3("componentMask", componentMask);
        lightingShader->SetBool("showNormals", showNormals);
        ApplyLight(*lightingShader, light);

        // 물체 그리기 : 물체마다 모델 행렬, 법선 행렬, 재질, 텍스처를 바꿔서 그림
        const auto drawObject = [&](const Mesh& mesh, const Texture& diffuseMap, const glm::mat4& model,
                                    const Material& material, const glm::vec2& texCoordScale)
        {
            lightingShader->SetMat4("model", model);
            lightingShader->SetMat3("normalMatrix", useNormalMatrix ? MakeNormalMatrix(model) : glm::mat3(model));
            lightingShader->SetVec2("texCoordScale", texCoordScale);
            ApplyMaterial(*lightingShader, material);
            diffuseMap.Bind(0);
            mesh.Draw();
        };
        drawObject(*cubeMesh, *atlasTexture, cubeModel, cubeMaterial, glm::vec2(1.0f));
        drawObject(*sphereMesh, *gridTexture, sphereModel, sphereMaterial, sphereTexScale);
        drawObject(*sphereMesh, *gridTexture, ellipsoidModel, ellipsoidMaterial, sphereTexScale);

        // 램프 그리기 : 점광원일 때만 광원 위치에 작은 큐브를 빛 색으로 그림
        if (light.Type == LightType::POINT)
        {
            glm::mat4 lampModel = glm::translate(glm::mat4(1.0f), light.Position);
            lampModel = glm::scale(lampModel, glm::vec3(0.15f));
            lampShader->Use();
            lampShader->SetMat4("model", lampModel);
            lampShader->SetMat4("view", view);
            lampShader->SetMat4("projection", projection);
            lampShader->SetVec3("lightColor", glm::vec3(1.0f));
            cubeMesh->Draw();
        }

        // Debug 출력 테스트(임시, 오류 검출 확인용) : F2를 누르면 VAO 없이 한 번 그림
        if (drawWithoutVAOTest)
        {
            drawWithoutVAOTest = false;
            std::cout << "Issuing glDrawArrays with no VAO bound (expect GL_INVALID_OPERATION)...\n";
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // 스크린샷 : 버퍼를 교환하기 전에 back buffer를 읽어 산출물 저장
        if (screenshotRequested)
        {
            screenshotRequested = false;
            if (auto savedPath = SaveScreenshot(fbWidth, fbHeight, CAPTURE_DIR); savedPath)
                std::cout << "Screenshot saved: " << savedPath->string() << '\n';
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 정리 : 컨텍스트가 살아 있을 때 메시, 텍스처, 셰이더를 먼저 파괴
    sphereMesh.reset();
    cubeMesh.reset();
    gridTexture.reset();
    atlasTexture.reset();
    lampShader.reset();
    lightingShader.reset();

    glfwTerminate();
    return 0;
}
