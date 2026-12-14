#include "ui/view_window.h"

#include "ui/view_canvas.h"

#include "scene/view.h"

#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <optional>

// 휠 줌 배율 : 휠 한 칸에 1.1배
constexpr float WHEEL_ZOOM_BASE = 1.1f;

// 오버레이 색 : 뷰 이름(활성 뷰는 노란색)
constexpr ImU32 LABEL_COLOR = IM_COL32(230, 230, 230, 255);
constexpr ImU32 ACTIVE_LABEL_COLOR = IM_COL32(255, 210, 80, 255);

bool DrawViewWindow(View& view, bool isActive, bool& clicked)
{
    // 캔버스 시작 : 창 열기, 표시 영역과 마우스 상태 (창이 안 보이면 이번 프레임은 그리지 않음)
    const std::optional<ViewCanvas> canvas = BeginViewCanvas(view.GetName().c_str());
    if (!canvas)
        return false;
    clicked = canvas->Clicked;

    // FBO 크기 맞추고 결과 표시
    view.Resize(canvas->PixelWidth(), canvas->PixelHeight());
    DrawViewTexture(*canvas, view.GetOutputTexture());

    // 오버레이 글자 : 왼쪽 위에 뷰 이름과 크기, 왼쪽 아래에 진단용이 아니라는 문구
    char label[96];
    std::snprintf(label, sizeof(label), "%s  %dx%d", view.GetName().c_str(), view.GetWidth(), view.GetHeight());
    DrawShadowedText(ImVec2(canvas->Min.x + 6.0f, canvas->Min.y + 4.0f), isActive ? ACTIVE_LABEL_COLOR : LABEL_COLOR,
                     label);
    DrawDiagnosticWarning(*canvas);

    // 마우스 입력 -> 뷰 명령 : 왼쪽 드래그 회전, 오른쪽/가운데 드래그 이동, 휠 줌
    const ImGuiIO& io = ImGui::GetIO();
    if (canvas->Active)
    {
        const float dx = io.MouseDelta.x * canvas->Scale.x;
        const float dy = io.MouseDelta.y * canvas->Scale.y;
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            view.Rotate(dx, dy);
        else if (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle))
            view.Pan(dx, dy);
    }
    if (canvas->Hovered && io.MouseWheel != 0.0f)
        view.Zoom(std::pow(WHEEL_ZOOM_BASE, io.MouseWheel));

    EndViewCanvas();
    return true;
}
