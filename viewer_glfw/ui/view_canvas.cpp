#include "ui/view_canvas.h"

#include <algorithm>

// 오버레이 색 : 진단용 아님 문구(회색), 글자 그림자
constexpr ImU32 WARNING_COLOR = IM_COL32(160, 160, 160, 230);
constexpr ImU32 SHADOW_COLOR = IM_COL32(0, 0, 0, 200);

ImVec2 ViewCanvas::MousePixel() const
{
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    return ImVec2((mouse.x - Min.x) * Scale.x, (mouse.y - Min.y) * Scale.y);
}

ImVec2 ViewCanvas::PixelToScreen(float px, float py) const
{
    return ImVec2(Min.x + px / Scale.x, Min.y + py / Scale.y);
}

std::optional<ViewCanvas> BeginViewCanvas(const char* windowName)
{
    // 창 시작 : 안쪽 여백을 0으로 해서 이미지가 창을 꽉 채우게 함. 스크롤은 끔(휠은 뷰 조작에 씀)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool visible =
        ImGui::Begin(windowName, nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!visible)
    {
        ImGui::End();
        return std::nullopt;
    }

    // 표시 영역 크기 : ImGui 좌표(창 좌표) 단위. 0이면 InvisibleButton이 assert하므로 최소 1
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size(std::max(available.x, 1.0f), std::max(available.y, 1.0f));

    // 입력 영역 : 이미지 크기의 보이지 않는 버튼을 두고 그 위의 드래그/휠을 받음
    ViewCanvas canvas;
    canvas.Min = ImGui::GetCursorScreenPos();
    canvas.Max = ImVec2(canvas.Min.x + size.x, canvas.Min.y + size.y);
    canvas.Scale = ImGui::GetIO().DisplayFramebufferScale;
    ImGui::InvisibleButton("##view_canvas", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    canvas.Hovered = ImGui::IsItemHovered();
    canvas.Active = ImGui::IsItemActive();
    canvas.Clicked = ImGui::IsItemActivated();
    return canvas;
}

void EndViewCanvas()
{
    ImGui::End();
}

void DrawViewTexture(const ViewCanvas& canvas, unsigned int textureId)
{
    // 결과 텍스처 표시 : 텍스처 좌표 v를 뒤집어서 붙임
    ImGui::GetWindowDrawList()->AddImage(static_cast<ImTextureID>(textureId), canvas.Min, canvas.Max,
                                         ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
}

void DrawShadowedText(const ImVec2& position, ImU32 color, const char* text)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddText(ImVec2(position.x + 1.0f, position.y + 1.0f), SHADOW_COLOR, text);
    drawList->AddText(position, color, text);
}

void DrawDiagnosticWarning(const ViewCanvas& canvas)
{
    // 진단용 아님 문구 : CLAUDE.md 의료 영상 규칙에 따라 모든 뷰에 표시
    const float lineHeight = ImGui::GetTextLineHeight();
    DrawShadowedText(ImVec2(canvas.Min.x + 6.0f, canvas.Max.y - lineHeight - 4.0f), WARNING_COLOR,
                     "Not for diagnostic use");
}
