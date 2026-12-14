#pragma once

#include "medical/window_level.h"

// 단면 설정 : 단면 뷰가 보여 줄 슬라이스 번호, Window/Level, 보간 방식 (UI가 보여 주고 바꾸는 데이터)
struct SliceSettings
{
    int SliceIndex = 0;                 // 축상 단면 번호 k (0 ~ 슬라이스 수 - 1)
    WindowLevel Window;                 // 표시할 HU 구간
    bool LinearInterpolation = true;    // true이면 GL_LINEAR, false이면 GL_NEAREST(원래 픽셀 그대로)
    bool ShowOrientationLabels = true;  // 화면 가장자리 방향 글자(A/P/R/L) 표시
};
