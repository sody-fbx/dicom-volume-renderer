#include "ui/slice_view_window.h"

#include "ui/view_canvas.h"

#include "medical/slice_renderer.h"
#include "medical/slice_view.h"

#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <optional>
#include <string>

// 확대/축소 감도 : 휠 한 칸 1.1배, 오른쪽 드래그 1픽셀당 1%
constexpr float WHEEL_ZOOM_BASE = 1.1f;
constexpr float DRAG_ZOOM_BASE = 1.01f;

// 오버레이 색 : 일반 글자, 활성 뷰 이름, 방향 글자
constexpr ImU32 LABEL_COLOR = IM_COL32(230, 230, 230, 255);
constexpr ImU32 ACTIVE_LABEL_COLOR = IM_COL32(255, 210, 80, 255);
constexpr ImU32 ORIENTATION_COLOR = IM_COL32(120, 220, 255, 255);

// 방향 글자 그리기 : 표시 영역 상하좌우 가장자리 가운데에 글자
static void DrawOrientationLabels(const ViewCanvas& canvas, const OrientationLabels& labels)
{
    const float margin = 6.0f;
    const float midX = (canvas.Min.x + canvas.Max.x) * 0.5f;
    const float midY = (canvas.Min.y + canvas.Max.y) * 0.5f;
    const float lineHeight = ImGui::GetTextLineHeight();

    // 글자 폭을 재서 가운데 정렬
    const auto textWidth = [](const std::string& text) { return ImGui::CalcTextSize(text.c_str()).x; };
    DrawShadowedText(ImVec2(midX - textWidth(labels.Top) * 0.5f, canvas.Min.y + margin), ORIENTATION_COLOR,
                     labels.Top.c_str());
    DrawShadowedText(ImVec2(midX - textWidth(labels.Bottom) * 0.5f, canvas.Max.y - lineHeight * 2.0f - margin),
                     ORIENTATION_COLOR, labels.Bottom.c_str());
    DrawShadowedText(ImVec2(canvas.Min.x + margin, midY - lineHeight * 0.5f), ORIENTATION_COLOR, labels.Left.c_str());
    DrawShadowedText(ImVec2(canvas.Max.x - textWidth(labels.Right) - margin, midY - lineHeight * 0.5f),
                     ORIENTATION_COLOR, labels.Right.c_str());
}

bool DrawSliceViewWindow(SliceView& view, SliceRenderer& renderer, bool isActive, bool& clicked)
{
    const std::optional<ViewCanvas> canvas = BeginViewCanvas(view.GetName().c_str());
    if (!canvas)
        return false;
    clicked = canvas->Clicked;

    view.Resize(canvas->PixelWidth(), canvas->PixelHeight());
    DrawViewTexture(*canvas, view.GetOutputTexture());

    const float lineHeight = ImGui::GetTextLineHeight();
    const SliceSettings& settings = renderer.GetSettings();
    char text[160];

    // 왼쪽 위 : 뷰 이름, 단면 번호(1부터), Window/Level
    const ImVec2 topLeft(canvas->Min.x + 6.0f, canvas->Min.y + 4.0f);
    DrawShadowedText(topLeft, isActive ? ACTIVE_LABEL_COLOR : LABEL_COLOR, view.GetName().c_str());
    if (renderer.GetVolume())
    {
        std::snprintf(text, sizeof(text), "Im: %d / %d", settings.SliceIndex + 1, renderer.GetSliceCount());
        DrawShadowedText(ImVec2(topLeft.x, topLeft.y + lineHeight), LABEL_COLOR, text);
        std::snprintf(text, sizeof(text), "W: %.0f  L: %.0f", settings.Window.Width, settings.Window.Center);
        DrawShadowedText(ImVec2(topLeft.x, topLeft.y + lineHeight * 2.0f), LABEL_COLOR, text);
        std::snprintf(text, sizeof(text), "%.3f mm/px", view.GetMmPerPixel());
        DrawShadowedText(ImVec2(topLeft.x, topLeft.y + lineHeight * 3.0f), LABEL_COLOR, text);
    }
    else
    {
        // 볼륨 없음 안내 : 표시 영역 가운데
        const char* message = "No DICOM loaded - see the DICOM section in the Settings panel";
        const ImVec2 size = ImGui::CalcTextSize(message);
        DrawShadowedText(ImVec2((canvas->Min.x + canvas->Max.x - size.x) * 0.5f,
                                (canvas->Min.y + canvas->Max.y - size.y) * 0.5f),
                         LABEL_COLOR, message);
    }

    // 방향 글자 : 화면 상하좌우가 환자의 어느 쪽인지 (A/P/R/L/S/I)
    if (settings.ShowOrientationLabels)
    {
        if (const std::optional<OrientationLabels> labels = renderer.GetOrientationLabels(); labels)
            DrawOrientationLabels(*canvas, *labels);
    }

    // 오른쪽 아래 : 커서가 가리키는 복셀의 번호, LPS 좌표(mm), HU
    if (canvas->Hovered)
    {
        const ImVec2 mouse = canvas->MousePixel();
        if (const std::optional<VoxelProbe> probe = renderer.Probe(view, mouse.x, mouse.y); probe)
        {
            char line1[96];
            char line2[96];
            std::snprintf(line1, sizeof(line1), "(%d, %d, %d)  HU: %d", probe->Index.x, probe->Index.y, probe->Index.z,
                          probe->HU);
            std::snprintf(line2, sizeof(line2), "LPS (%.1f, %.1f, %.1f) mm", probe->PatientPosition.x,
                          probe->PatientPosition.y, probe->PatientPosition.z);
            const float width1 = ImGui::CalcTextSize(line1).x;
            const float width2 = ImGui::CalcTextSize(line2).x;
            DrawShadowedText(ImVec2(canvas->Max.x - width1 - 6.0f, canvas->Max.y - lineHeight * 2.0f - 4.0f),
                             LABEL_COLOR, line1);
            DrawShadowedText(ImVec2(canvas->Max.x - width2 - 6.0f, canvas->Max.y - lineHeight - 4.0f), LABEL_COLOR,
                             line2);
        }
    }
    DrawDiagnosticWarning(*canvas);

    // 마우스 입력 -> 명령 : 왼쪽 W/L, 가운데 이동, 오른쪽 확대/축소, 휠 단면 (Ctrl+휠 확대/축소)
    const ImGuiIO& io = ImGui::GetIO();
    if (canvas->Active)
    {
        const float dx = io.MouseDelta.x * canvas->Scale.x;
        const float dy = io.MouseDelta.y * canvas->Scale.y;
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            renderer.AdjustWindowLevel(dx, dy);
        else if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
            view.Pan(dx, dy);
        else if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
            view.Zoom(std::pow(DRAG_ZOOM_BASE, -dy));
    }
    if (canvas->Hovered && io.MouseWheel != 0.0f)
    {
        if (io.KeyCtrl)
            view.Zoom(std::pow(WHEEL_ZOOM_BASE, io.MouseWheel));
        else
            renderer.ScrollSlice(io.MouseWheel > 0.0f ? -1 : 1);
    }

    EndViewCanvas();
    return true;
}
