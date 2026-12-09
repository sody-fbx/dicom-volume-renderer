#include "scene/view.h"

#include "gl/screenshot.h"

#include <utility>

// 투영 범위 : near/far 평면(월드 단위)
constexpr float NEAR_PLANE = 0.1f;
constexpr float FAR_PLANE = 100.0f;

std::optional<View> View::Create(std::string name, const OrbitCamera& camera, ProjectionMode projectionMode,
                                 bool rotationEnabled)
{
    // FBO 두 개 생성 : 크기는 처음 Resize()가 불릴 때 정해지므로 1 * 1로 시작
    std::optional<Framebuffer> sceneFramebuffer = Framebuffer::Create(1, 1);
    std::optional<Framebuffer> postFramebuffer = Framebuffer::Create(1, 1);
    if (!sceneFramebuffer || !postFramebuffer)
        return std::nullopt;

    return View(std::move(name), camera, projectionMode, rotationEnabled, std::move(*sceneFramebuffer),
                std::move(*postFramebuffer));
}

View::View(std::string viewName, const OrbitCamera& viewCamera, ProjectionMode mode, bool canRotate,
           Framebuffer sceneFramebuffer, Framebuffer postFramebuffer)
    : name(std::move(viewName)), camera(viewCamera), projectionMode(mode), rotationEnabled(canRotate),
      sceneFBO(std::move(sceneFramebuffer)), postFBO(std::move(postFramebuffer))
{
}

void View::Resize(int width, int height)
{
    sceneFBO.Resize(width, height);
    postFBO.Resize(width, height);
}

void View::Rotate(float dxPixels, float dyPixels)
{
    // 회전 잠금 : 방향이 고정된 직교 뷰는 회전 명령을 무시
    if (rotationEnabled)
        camera.Rotate(dxPixels, dyPixels);
}

void View::Pan(float dxPixels, float dyPixels)
{
    // 이동(pan) : 이 뷰 FBO의 높이(픽셀)를 기준으로 "1픽셀 = 월드 몇 단위"를 계산하게 넘김
    camera.Pan(dxPixels, dyPixels, static_cast<float>(GetHeight()));
}

void View::Zoom(float factor)
{
    camera.Zoom(factor);
}

void View::ResetCamera()
{
    camera.Reset();
}

glm::mat4 View::GetViewMatrix() const
{
    return camera.GetViewMatrix();
}

glm::mat4 View::GetProjectionMatrix() const
{
    // 투영 행렬 : 종횡비는 이 뷰 FBO의 너비/높이. 직교 투영 크기는 궤도 거리 깊이에서 원근과 같은 크기
    const float aspect = static_cast<float>(GetWidth()) / static_cast<float>(GetHeight());
    return MakeProjection(projectionMode, camera.GetFov(), aspect, camera.GetDistance(), NEAR_PLANE, FAR_PLANE);
}

glm::vec3 View::GetCameraPosition() const
{
    return camera.GetPosition();
}

glm::vec3 View::GetCameraFront() const
{
    return glm::normalize(camera.GetTarget() - camera.GetPosition());
}

const Framebuffer& View::GetOutputFramebuffer() const
{
    return postEffect == PostEffect::NONE ? sceneFBO : postFBO;
}

GLuint View::GetOutputTexture() const
{
    return GetOutputFramebuffer().GetColorTexture();
}

std::optional<std::filesystem::path> View::SaveScreenshot(const std::filesystem::path& directory) const
{
    // FBO 읽기 : 결과 FBO를 바인딩하면 glReadPixels가 back buffer 대신 그 FBO의 색 첨부를 읽음
    const Framebuffer& output = GetOutputFramebuffer();
    output.Bind();
    std::optional<std::filesystem::path> savedPath = ::SaveScreenshot(output.GetWidth(), output.GetHeight(), directory);
    Framebuffer::BindDefault();
    return savedPath;
}
