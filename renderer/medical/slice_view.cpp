#include "medical/slice_view.h"

#include "gl/screenshot.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <utility>

// 화면 맞춤 여백 : 단면이 화면의 약 95%를 차지하도록 배율을 5% 키움
constexpr float FIT_MARGIN = 1.05f;

// 확대/축소 한계 : 픽셀당 mm 범위 (0.01 mm = 아주 크게 확대, 10 mm = 아주 작게)
constexpr float MIN_MM_PER_PIXEL = 0.01f;
constexpr float MAX_MM_PER_PIXEL = 10.0f;

std::optional<SliceView> SliceView::Create(SliceAxis axis)
{
    // FBO 생성 : 크기는 처음 Resize()가 불릴 때 정해지므로 1 * 1로 시작
    std::optional<Framebuffer> framebuffer = Framebuffer::Create(1, 1);
    if (!framebuffer)
        return std::nullopt;
    return SliceView(axis, std::move(*framebuffer));
}

SliceView::SliceView(SliceAxis sliceAxis, Framebuffer framebuffer)
    : axis(sliceAxis), name(AxisName(sliceAxis)), FBO(std::move(framebuffer))
{
}

void SliceView::Resize(int width, int height)
{
    FBO.Resize(width, height);
    // 예약된 화면 맞춤 : ImGui 창 크기가 정해진 첫 프레임에 실행
    if (fitPending && width > 1 && height > 1)
        FitToView();
}

void SliceView::SetPlaneSize(const glm::vec2& sizeMm)
{
    planeSize = glm::max(sizeMm, glm::vec2(1e-3f));
    ResetCamera();
}

void SliceView::Pan(float dxPixels, float dyPixels)
{
    // 이동(pan) : 커서를 오른쪽으로 끌면 영상도 오른쪽으로 움직이도록 중심을 반대로 옮김
    center -= glm::vec2(dxPixels, dyPixels) * mmPerPixel;
}

void SliceView::Zoom(float factor)
{
    // 확대/축소 : 배율이 1보다 크면 확대(픽셀당 mm가 줄어듦). 화면 가운데를 기준으로 함
    if (factor > 0.0f)
        mmPerPixel = std::clamp(mmPerPixel / factor, MIN_MM_PER_PIXEL, MAX_MM_PER_PIXEL);
}

void SliceView::ResetCamera()
{
    fitPending = true;
    if (GetWidth() > 1 && GetHeight() > 1)
        FitToView();
}

void SliceView::FitToView()
{
    // 배율 : 가로/세로 중 더 빡빡한 쪽에 맞춤 (단면 전체가 보이게)
    const float mmPerPixelX = planeSize.x / static_cast<float>(GetWidth());
    const float mmPerPixelY = planeSize.y / static_cast<float>(GetHeight());
    mmPerPixel = std::clamp(std::max(mmPerPixelX, mmPerPixelY) * FIT_MARGIN, MIN_MM_PER_PIXEL, MAX_MM_PER_PIXEL);
    center = planeSize * 0.5f;
    fitPending = false;
}

glm::vec2 SliceView::PixelToPlane(float px, float py) const
{
    // 화면 가운데에서 몇 픽셀 떨어졌는지 X 픽셀당 mm + 중심 위치
    const glm::vec2 fromCenter(px - static_cast<float>(GetWidth()) * 0.5f, py - static_cast<float>(GetHeight()) * 0.5f);
    return center + fromCenter * mmPerPixel;
}

glm::vec2 SliceView::PlaneToScreen(const glm::vec2& planeMm) const
{
    // 중심에서 몇 mm 떨어졌는지 / 픽셀당 mm + 화면 가운데
    const glm::vec2 screenCenter(static_cast<float>(GetWidth()) * 0.5f, static_cast<float>(GetHeight()) * 0.5f);
    return screenCenter + (planeMm - center) / mmPerPixel;
}

glm::mat4 SliceView::GetProjectionMatrix() const
{
    // 직교 투영 범위 : 중심 +- (화면 크기의 절반 X 픽셀당 mm)
    const float halfWidth = static_cast<float>(GetWidth()) * 0.5f * mmPerPixel;
    const float halfHeight = static_cast<float>(GetHeight()) * 0.5f * mmPerPixel;
    return glm::ortho(center.x - halfWidth, center.x + halfWidth, center.y + halfHeight, center.y - halfHeight, -1.0f,
                      1.0f);
}

std::optional<std::filesystem::path> SliceView::SaveScreenshot(const std::filesystem::path& directory) const
{
    FBO.Bind();
    std::optional<std::filesystem::path> savedPath = ::SaveScreenshot(GetWidth(), GetHeight(), directory);
    Framebuffer::BindDefault();
    return savedPath;
}
