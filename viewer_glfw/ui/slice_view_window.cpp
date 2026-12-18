#include "ui/slice_view_window.h"

#include "ui/view_canvas.h"
#include "viewer_state.h"

#include "medical/measurement.h"
#include "medical/slice_plane.h"
#include "medical/slice_renderer.h"
#include "medical/slice_view.h"

#include <imgui.h>

#include <algorithm>
#include <array>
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

// 단면 색 : 축상 빨강, 관상 초록, 시상 노랑 (AxisIndex 순서). 뷰 이름 앞의 네모와 다른 뷰에 그린 십자선이 같은 색
constexpr std::array<ImU32, 3> AXIS_COLORS{ IM_COL32(240, 90, 80, 230), IM_COL32(90, 210, 110, 230),
                                            IM_COL32(240, 210, 80, 230) };

// 측정 색 : 선과 글자, 선 아래 그림자, 글자 배경
constexpr ImU32 MEASUREMENT_COLOR = IM_COL32(90, 230, 255, 255);
constexpr ImU32 MEASUREMENT_SHADOW_COLOR = IM_COL32(0, 0, 0, 180);
constexpr ImU32 LABEL_BACKGROUND_COLOR = IM_COL32(0, 0, 0, 150);

// 십자선 가운데 빈 틈과 측정 끝점 크기 (창 좌표)
constexpr float CROSSHAIR_GAP = 10.0f;
constexpr float MEASUREMENT_HANDLE = 4.0f;

// 십자선 그리기 : 세로선과 가로선을 각각 그 선이 나타내는 단면의 색으로
static void DrawCrosshair(const ViewCanvas& canvas, const ImVec2& center, SliceAxis axis)
{
    const CrosshairAxes lines = GetCrosshairAxes(axis);
    const ImU32 verticalColor = AXIS_COLORS[AxisIndex(lines.Vertical)];
    const ImU32 horizontalColor = AXIS_COLORS[AxisIndex(lines.Horizontal)];
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddLine(ImVec2(center.x, canvas.Min.y), ImVec2(center.x, center.y - CROSSHAIR_GAP), verticalColor);
    drawList->AddLine(ImVec2(center.x, center.y + CROSSHAIR_GAP), ImVec2(center.x, canvas.Max.y), verticalColor);
    drawList->AddLine(ImVec2(canvas.Min.x, center.y), ImVec2(center.x - CROSSHAIR_GAP, center.y), horizontalColor);
    drawList->AddLine(ImVec2(center.x + CROSSHAIR_GAP, center.y), ImVec2(canvas.Max.x, center.y), horizontalColor);
}

// 측정 그리기 : 도형을 그리고 옆에 결과 글자를 씀
static void DrawMeasurement(const Measurement& item, const ImVec2& start, const ImVec2& end)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 topLeft(std::min(start.x, end.x), std::min(start.y, end.y));
    const ImVec2 bottomRight(std::max(start.x, end.x), std::max(start.y, end.y));
    const ImVec2 center((start.x + end.x) * 0.5f, (start.y + end.y) * 0.5f);
    const ImVec2 radius((bottomRight.x - topLeft.x) * 0.5f, (bottomRight.y - topLeft.y) * 0.5f);
    ImVec2 labelPosition(bottomRight.x + 6.0f, topLeft.y);
    char text[160] = "";

    // 도형 : 두꺼운 어두운 선을 깔고 그 위에 밝은 선을 겹침 (밝은 뼈 위에서도 보이게)
    const auto strokeTwice = [](const auto& draw)
    {
        draw(MEASUREMENT_SHADOW_COLOR, 3.5f);
        draw(MEASUREMENT_COLOR, 1.5f);
    };
    switch (item.Type)
    {
    case MeasurementType::DISTANCE:
        strokeTwice([&](ImU32 color, float thickness) { drawList->AddLine(start, end, color, thickness); });
        drawList->AddCircleFilled(start, MEASUREMENT_HANDLE * 0.75f, MEASUREMENT_COLOR);
        drawList->AddCircleFilled(end, MEASUREMENT_HANDLE * 0.75f, MEASUREMENT_COLOR);
        labelPosition = ImVec2(end.x + 8.0f, end.y - ImGui::GetTextLineHeight() * 0.5f);
        if (item.DistanceMm)
            std::snprintf(text, sizeof(text), "%.2f mm", *item.DistanceMm);
        break;
    case MeasurementType::HU_POINT:
        strokeTwice([&](ImU32 color, float thickness)
                    { drawList->AddCircle(start, MEASUREMENT_HANDLE, color, 0, thickness); });
        labelPosition = ImVec2(start.x + 8.0f, start.y - ImGui::GetTextLineHeight() * 0.5f);
        if (item.HU)
            std::snprintf(text, sizeof(text), "%d HU", *item.HU);
        break;
    case MeasurementType::ELLIPSE_ROI:
        strokeTwice([&](ImU32 color, float thickness)
                    { drawList->AddEllipse(center, radius, color, 0.0f, 0, thickness); });
        break;
    case MeasurementType::RECTANGLE_ROI:
        strokeTwice([&](ImU32 color, float thickness)
                    { drawList->AddRect(topLeft, bottomRight, color, 0.0f, ImDrawFlags_None, thickness); });
        break;
    }

    // ROI 글자 : 평균과 표준편차, 최소와 최대, 넓이
    if (item.Roi)
        std::snprintf(text, sizeof(text), "Mean %.1f  SD %.1f HU\nMin %d  Max %d\nArea %.1f mm2", item.Roi->Mean,
                      item.Roi->StdDev, item.Roi->Min, item.Roi->Max, item.Roi->AreaMm2);

    // 글자 배경 : 반투명 검정 상자를 깔아 밝은 장기 위에서도 숫자가 읽히게 함
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    drawList->AddRectFilled(ImVec2(labelPosition.x - 3.0f, labelPosition.y - 1.0f),
                            ImVec2(labelPosition.x + textSize.x + 3.0f, labelPosition.y + textSize.y + 1.0f),
                            LABEL_BACKGROUND_COLOR, 3.0f);
    DrawShadowedText(labelPosition, MEASUREMENT_COLOR, text);
}

// 왼쪽 버튼 처리 : 누른 순간 도구를 정하고, 끄는 동안 그 도구의 명령을 보내고, 떼면 끝냄
static void HandleToolInput(const ViewCanvas& canvas, const SliceView& view, SliceRenderer& renderer, ViewerState& state)
{
    // 도구 -> 측정 종류 : 측정 도구가 아니면 std::nullopt
    const auto measurementType = [](MouseTool tool) -> std::optional<MeasurementType>
    {
        switch (tool)
        {
        case MouseTool::DISTANCE: return MeasurementType::DISTANCE;
        case MouseTool::HU_POINT: return MeasurementType::HU_POINT;
        case MouseTool::ELLIPSE_ROI: return MeasurementType::ELLIPSE_ROI;
        case MouseTool::RECTANGLE_ROI: return MeasurementType::RECTANGLE_ROI;
        default: return std::nullopt;
        }
    };

    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = canvas.MousePixel();

    // 누른 순간 : Shift를 누르고 있으면 어느 도구에서든 십자선
    if (canvas.Clicked && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        state.DragTool = io.KeyShift ? MouseTool::CROSSHAIR : state.SliceTool;
        if (const std::optional<MeasurementType> type = measurementType(*state.DragTool); type)
            renderer.BeginMeasurement(view, *type, mouse.x, mouse.y);
    }

    // 뗀 순간 : 그리던 측정을 완성하고 도구를 비움
    if (state.DragTool && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        renderer.FinishMeasurement();
        state.DragTool.reset();
    }

    // 끄는 동안 : 이 뷰에서 누르기 시작한 경우만(Active)
    if (!canvas.Active || !state.DragTool)
        return;
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        if (*state.DragTool == MouseTool::WINDOW_LEVEL)
            renderer.AdjustWindowLevel(io.MouseDelta.x * canvas.Scale.x, io.MouseDelta.y * canvas.Scale.y);
        else if (*state.DragTool == MouseTool::CROSSHAIR)
            renderer.MoveCrosshair(view, mouse.x, mouse.y);
        else
            renderer.UpdateMeasurement(view, mouse.x, mouse.y);
    }
}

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

bool DrawSliceViewWindow(SliceView& view, SliceRenderer& renderer, ViewerState& state, bool isActive, bool& clicked)
{
    const std::optional<ViewCanvas> canvas = BeginViewCanvas(view.GetName().c_str());
    if (!canvas)
        return false;
    clicked = canvas->Clicked;

    view.Resize(canvas->PixelWidth(), canvas->PixelHeight());
    DrawViewTexture(*canvas, view.GetOutputTexture());

    const float lineHeight = ImGui::GetTextLineHeight();
    const SliceSettings& settings = renderer.GetSettings();
    const SliceAxis axis = view.GetAxis();
    char text[160];

    // 십자선과 측정 : 코어가 계산한 FBO 픽셀 위치를 화면 좌표로 바꿔 그림. 글자보다 먼저 그려서 글자가 위에 오게 함
    if (settings.ShowCrosshair)
    {
        if (const std::optional<glm::vec2> position = renderer.GetCrosshairPosition(view); position)
            DrawCrosshair(*canvas, canvas->PixelToScreen(position->x, position->y), axis);
    }
    if (settings.ShowMeasurements)
    {
        for (const Measurement& item : renderer.GetMeasurements().GetItems())
        {
            if (const std::optional<ScreenSegment> segment = renderer.GetMeasurementSegment(view, item); segment)
                DrawMeasurement(item, canvas->PixelToScreen(segment->Start.x, segment->Start.y),
                                canvas->PixelToScreen(segment->End.x, segment->End.y));
        }
    }

    // 왼쪽 위 : 단면 색 네모와 뷰 이름, 단면 번호(1부터), Window/Level
    const ImVec2 topLeft(canvas->Min.x + 6.0f, canvas->Min.y + 4.0f);
    const float swatch = lineHeight * 0.7f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(topLeft.x, topLeft.y + lineHeight * 0.15f),
                                              ImVec2(topLeft.x + swatch, topLeft.y + lineHeight * 0.15f + swatch),
                                              AXIS_COLORS[AxisIndex(axis)]);
    DrawShadowedText(ImVec2(topLeft.x + swatch + 5.0f, topLeft.y), isActive ? ACTIVE_LABEL_COLOR : LABEL_COLOR,
                     view.GetName().c_str());
    if (renderer.GetVolume())
    {
        std::snprintf(text, sizeof(text), "Im: %d / %d", renderer.GetSliceIndex(axis) + 1,
                      renderer.GetSliceCount(axis));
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
        if (const std::optional<OrientationLabels> labels = renderer.GetOrientationLabels(axis); labels)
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

    // 마우스 입력 -> 명령 : 왼쪽 고른 도구, 가운데 이동, 오른쪽 확대/축소, 휠 단면 (Ctrl+휠 확대/축소)
    HandleToolInput(*canvas, view, renderer, state);
    const ImGuiIO& io = ImGui::GetIO();
    if (canvas->Active)
    {
        const float dx = io.MouseDelta.x * canvas->Scale.x;
        const float dy = io.MouseDelta.y * canvas->Scale.y;
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle))
            view.Pan(dx, dy);
        else if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
            view.Zoom(std::pow(DRAG_ZOOM_BASE, -dy));
    }
    if (canvas->Hovered && io.MouseWheel != 0.0f)
    {
        if (io.KeyCtrl)
            view.Zoom(std::pow(WHEEL_ZOOM_BASE, io.MouseWheel));
        else
            renderer.ScrollSlice(axis, io.MouseWheel > 0.0f ? -1 : 1);
    }

    EndViewCanvas();
    return true;
}
