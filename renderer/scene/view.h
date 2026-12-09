#pragma once

#include "gl/framebuffer.h"
#include "scene/orbit_camera.h"
#include "scene/projection.h"

#include <glad/gl.h>

#include <glm/glm.hpp>

#include <filesystem>
#include <optional>
#include <string>

// 후처리 효과 : 장면을 그린 뒤 화면 사각형 셰이더(post_process.fs)로 픽셀을 바꾸는 효과
enum class PostEffect
{
    NONE,           // 효과 없음
    INVERSION,      // 색 반전
    GRAYSCALE,      // 흑백(휘도 가중 평균)
    SHARPEN,        // 선명 커널
    BLUR,           // 흐림 커널
    EDGE            // 경계 검출 커널
};

// 뷰 : 장면을 보는 화면 하나. 자기 카메라, 투영 방식, 후처리 효과와 결과를 담을 FBO를 가짐
class View
{
public:
    // 뷰 생성 : 이름, 카메라 초기 상태, 투영 방식, 회전 허용 여부로 뷰와 FBO 두 개(장면용, 후처리용)를 만듬. FBO 생성에 실패하면 std::nullopt
    [[nodiscard]] static std::optional<View> Create(std::string name, const OrbitCamera& camera,
                                                    ProjectionMode projectionMode, bool rotationEnabled);

    // 크기 변경 : 두 FBO를 width * height 픽셀로 맞춤 (뷰어가 표시 영역 크기 * 화면 배율을 넘김)
    void Resize(int width, int height);

    // 카메라 명령 : 픽셀 단위 드래그량과 휠 배율을 궤도 카메라에 전달
    void Rotate(float dxPixels, float dyPixels);
    void Pan(float dxPixels, float dyPixels);
    void Zoom(float factor);
    void ResetCamera();

    void SetProjectionMode(ProjectionMode mode) { projectionMode = mode; }
    void SetPostEffect(PostEffect effect) { postEffect = effect; }

    [[nodiscard]] const std::string& GetName() const { return name; }
    [[nodiscard]] ProjectionMode GetProjectionMode() const { return projectionMode; }
    [[nodiscard]] PostEffect GetPostEffect() const { return postEffect; }
    [[nodiscard]] bool IsRotationEnabled() const { return rotationEnabled; }
    [[nodiscard]] int GetWidth() const { return sceneFBO.GetWidth(); }
    [[nodiscard]] int GetHeight() const { return sceneFBO.GetHeight(); }

    // 카메라 행렬과 벡터 : 렌더러가 유니폼과 헤드라이트 방향을 정할 때 씀
    [[nodiscard]] glm::mat4 GetViewMatrix() const;
    [[nodiscard]] glm::mat4 GetProjectionMatrix() const;
    [[nodiscard]] glm::vec3 GetCameraPosition() const;
    [[nodiscard]] glm::vec3 GetCameraFront() const;

    // FBO 접근 : 렌더러가 장면 FBO에 그리고, 효과가 있으면 후처리 FBO에 한 번 더 그림
    [[nodiscard]] const Framebuffer& GetSceneFramebuffer() const { return sceneFBO; }
    [[nodiscard]] const Framebuffer& GetPostFramebuffer() const { return postFBO; }

    // 결과 텍스처 : 뷰어가 화면에 표시할 텍스처 ID (효과가 있으면 후처리 FBO, 없으면 장면 FBO의 색 텍스처)
    [[nodiscard]] GLuint GetOutputTexture() const;

    // 뷰 스크린샷 : 결과 FBO를 읽어 PNG로 저장 (UI 없이 이 뷰만)
    [[nodiscard]] std::optional<std::filesystem::path> SaveScreenshot(const std::filesystem::path& directory) const;

private:
    View(std::string viewName, const OrbitCamera& viewCamera, ProjectionMode mode, bool canRotate,
         Framebuffer sceneFramebuffer, Framebuffer postFramebuffer);

    // 결과 FBO : 효과 여부에 따라 화면에 보일 FBO를 고름
    [[nodiscard]] const Framebuffer& GetOutputFramebuffer() const;

    std::string name;
    OrbitCamera camera;
    ProjectionMode projectionMode;
    bool rotationEnabled;
    PostEffect postEffect = PostEffect::NONE;
    Framebuffer sceneFBO;
    Framebuffer postFBO;
};
