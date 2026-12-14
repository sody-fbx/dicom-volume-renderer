#include "medical/window_level.h"

#include <gtest/gtest.h>

// 컴파일 시간 검사 : ApplyWindow가 constexpr이라 static_assert로도 확인할 수 있음
static_assert(ApplyWindow(-2000.0f, WindowLevel{ 40.0f, 400.0f }) == 0.0f);
static_assert(ApplyWindow(2000.0f, WindowLevel{ 40.0f, 400.0f }) == 1.0f);

// 창 경계 : 구간 아래는 검정(0), 위는 흰색(1)
TEST(WindowLevelTest, ClampsOutsideWindow)
{
    const WindowLevel window{ 40.0f, 400.0f };
    EXPECT_FLOAT_EQ(ApplyWindow(-1000.0f, window), 0.0f);
    EXPECT_FLOAT_EQ(ApplyWindow(-160.0f, window), 0.0f);
    EXPECT_FLOAT_EQ(ApplyWindow(241.0f, window), 1.0f);
    EXPECT_FLOAT_EQ(ApplyWindow(3000.0f, window), 1.0f);
}

// 창 가운데 : Center 부근이 중간 밝기, 구간 안에서 HU가 커질수록 밝아짐
TEST(WindowLevelTest, CenterMapsToMiddleGray)
{
    const WindowLevel window{ 40.0f, 400.0f };
    // DICOM 식의 -0.5 보정 때문에 정확히 0.5가 되는 HU는 Center - 0.5
    EXPECT_NEAR(ApplyWindow(39.5f, window), 0.5f, 1e-6f);
    EXPECT_LT(ApplyWindow(0.0f, window), ApplyWindow(100.0f, window));
}

// 폭 1 : 문턱값(threshold) 처리. Center 아래는 0, 위는 1
TEST(WindowLevelTest, WidthOneIsThreshold)
{
    const WindowLevel window{ 100.0f, 1.0f };
    EXPECT_FLOAT_EQ(ApplyWindow(99.0f, window), 0.0f);
    EXPECT_FLOAT_EQ(ApplyWindow(101.0f, window), 1.0f);
}

// 드래그 조절 : 오른쪽 = 폭 증가, 아래 = Center 증가, 폭은 1 아래로 내려가지 않음
TEST(WindowLevelTest, DragAdjustsWidthAndCenter)
{
    const WindowLevel window{ 40.0f, 400.0f };
    const WindowLevel wider = AdjustWindowByDrag(window, 10.0f, 0.0f);
    EXPECT_GT(wider.Width, window.Width);
    EXPECT_FLOAT_EQ(wider.Center, window.Center);

    const WindowLevel higher = AdjustWindowByDrag(window, 0.0f, 10.0f);
    EXPECT_GT(higher.Center, window.Center);
    EXPECT_FLOAT_EQ(higher.Width, window.Width);

    const WindowLevel collapsed = AdjustWindowByDrag(window, -100000.0f, 0.0f);
    EXPECT_FLOAT_EQ(collapsed.Width, MIN_WINDOW_WIDTH);
}

// 프리셋 : 모든 프리셋의 폭이 1 이상
TEST(WindowLevelTest, PresetsHaveValidWidth)
{
    for (const WindowPreset& preset : WINDOW_PRESETS)
        EXPECT_GE(preset.Window.Width, MIN_WINDOW_WIDTH) << preset.Name;
}
