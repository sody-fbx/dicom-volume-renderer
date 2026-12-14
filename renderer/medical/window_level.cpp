#include "medical/window_level.h"

// 드래그 감도 : Width 1000 HU에서 1픽셀당 몇 HU를 바꿀지
constexpr float DRAG_HU_PER_PIXEL_AT_1000 = 2.0f;

WindowLevel AdjustWindowByDrag(const WindowLevel& window, float dxPixels, float dyPixels)
{
    // 감도 계산 : 현재 폭에 비례하되, 아주 좁은 창에서도 최소 0.1 HU씩은 움직이게 함
    const float huPerPixel = std::max(window.Width / 1000.0f * DRAG_HU_PER_PIXEL_AT_1000, 0.1f);

    WindowLevel result = window;
    result.Width = std::max(window.Width + dxPixels * huPerPixel, MIN_WINDOW_WIDTH);
    result.Center = window.Center + dyPixels * huPerPixel;
    return result;
}
