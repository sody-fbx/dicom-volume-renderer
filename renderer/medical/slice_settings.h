#pragma once

#include "medical/window_level.h"

#include <glm/glm.hpp>

// 단면 설정 : 세 단면이 함께 쓰는 십자선 위치, Window/Level, 보간 방식 (UI가 보여 주고 바꾸는 데이터)
struct SliceSettings
{
    // 십자선 복셀 : 세 단면이 만나는 복셀 번호 (i, j, k)
    glm::ivec3 Crosshair = glm::ivec3(0);
    // 표시할 HU 구간 (세 단면 공통)
    WindowLevel Window;
    // 보간 : true이면 GL_LINEAR, false이면 GL_NEAREST(원래 복셀 그대로)
    bool LinearInterpolation = true;
    // 오버레이 표시 여부 : 방향 글자(A/P/R/L/S/I), 십자선, 측정
    bool ShowOrientationLabels = true;
    bool ShowCrosshair = true;
    bool ShowMeasurements = true;
};
