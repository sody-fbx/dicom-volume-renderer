#pragma once

#include <algorithm>
#include <array>

// Window/Level : HU 범위 중 화면 밝기 0~1에 펼칠 구간. Center(=Level)가 가운데, Width가 폭
struct WindowLevel
{
    float Center = 40.0f;   // 구간 가운데 HU (Level)
    float Width = 400.0f;   // 구간 폭 HU (1 이상)
};

// 최소 창 폭 : DICOM 표준은 Window Width >= 1을 요구
constexpr float MIN_WINDOW_WIDTH = 1.0f;

// Window/Level 적용 : HU 하나를 0(검정)~1(흰색) 밝기로 바꿈 (DICOM PS3.3 C.11.2.1.2.1 선형 함수)
[[nodiscard]] constexpr float ApplyWindow(float hu, const WindowLevel& window)
{
    const float center = window.Center - 0.5f;
    const float width = std::max(window.Width, MIN_WINDOW_WIDTH) - 1.0f;
    if (width <= 0.0f)
        return hu <= center ? 0.0f : 1.0f;
    if (hu <= center - width / 2.0f)
        return 0.0f;
    if (hu > center + width / 2.0f)
        return 1.0f;
    return (hu - center) / width + 0.5f;
}

// 드래그로 Window/Level 조절 : 가로 드래그는 Width, 세로 드래그는 Center를 바꿈 (단위는 화면 픽셀)
[[nodiscard]] WindowLevel AdjustWindowByDrag(const WindowLevel& window, float dxPixels, float dyPixels);

// 창 프리셋 : 이름과 Window/Level (Radiopaedia "Windowing (CT)" 문서의 대표값)
struct WindowPreset
{
    const char* Name;
    WindowLevel Window;
};

// 창 프리셋 목록 : 복부(연부조직)를 첫 번째(기본값)로 둠
inline constexpr std::array<WindowPreset, 6> WINDOW_PRESETS{ {
    { "Abdomen", { 40.0f, 400.0f } },
    { "Mediastinum", { 50.0f, 350.0f } },
    { "Liver", { 30.0f, 150.0f } },
    { "Lung", { -600.0f, 1500.0f } },
    { "Bone", { 400.0f, 1800.0f } },
    { "Brain", { 40.0f, 80.0f } },
} };
