#pragma once

#include "gl/mesh.h"
#include "gl/shader.h"
#include "gl/texture.h"
#include "scene/light.h"
#include "scene/scene_settings.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <optional>

class View;

// 장면 렌더러 : 장면을 View의 FBO에 그림
class SceneRenderer
{
public:
    // 장면 렌더러 생성 : resourceDir 아래 셰이더, 텍스처를 읽고 메시 생성. 하나라도 실패하면 std::nullopt
    [[nodiscard]] static std::optional<SceneRenderer> Create(const std::filesystem::path& resourceDir);

    // 시간 진행 : 점광원 궤도 각도를 deltaTime(초)만큼 진행 (프레임마다 한 번, 뷰 개수와 무관)
    void Update(float deltaTime);

    // 그리기 : 장면을 view의 장면 FBO에 그리고, 후처리 효과가 있으면 후처리 FBO에 한 번 더 그림. 끝나면 기본 프레임버퍼로 되돌림
    void Render(const View& view) const;

    // 장면 설정 : UI가 직접 읽고 바꾸는 설정 구조체
    [[nodiscard]] SceneSettings& GetSettings() { return settings; }
    [[nodiscard]] const SceneSettings& GetSettings() const { return settings; }

private:
    SceneRenderer(Shader lighting, Shader lamp, Shader post, Texture atlas, Texture grid, Mesh cube, Mesh sphere,
                  Mesh quad);

    // 장면 그리기 : 조명 셰이더로 물체 세 개, 점광원이면 램프까지 (현재 바인딩된 FBO에)
    void DrawScene(const View& view) const;

    // 후처리 그리기 : 장면 FBO 텍스처를 화면 사각형에 붙여 후처리 FBO에 그림
    void DrawPostProcess(const View& view) const;

    // 현재 광원 : 설정과 궤도 각도로 Light 구조체를 만듬. 헤드라이트 방향은 뷰의 카메라 시선
    [[nodiscard]] Light MakeLight(const View& view) const;

    Shader lightingShader;
    Shader lampShader;
    Shader postShader;
    Texture atlasTexture;
    Texture gridTexture;
    Mesh cubeMesh;
    Mesh sphereMesh;
    Mesh quadMesh;

    SceneSettings settings;
    float lightAngle = 0.0f;
};
