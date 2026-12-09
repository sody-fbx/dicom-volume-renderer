#include "ui/view_window.h"

#include "scene/view.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

// 휠 줌 배율 : 휠 한 칸에 1.1배
constexpr float WHEEL_ZOOM_BASE = 1.1f;

// 오버레이 색 : 뷰 이름(활성 뷰는 노란색), 경고 문구
constexpr ImU32 LABEL_COLOR = IM_COL32(230, 230, 230, 255);
constexpr ImU32 ACTIVE_LABEL_COLOR = IM_COL32(255, 210, 80, 255);
constexpr ImU32 WARNING_COLOR = IM_COL32(255, 120, 120, 220);

bool DrawViewWindow(View& view, bool isActive, bool& clicked)
{
    // 창 시작 : 안쪽 여백을 0으로 해서 이미지가 창을 꽉 채우게 함. 스크롤은 끔(휠은 줌에 씀)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool visible = ImGui::Begin(view.GetName().c_str(), nullptr,
                                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (!visible)
    {
        ImGui::End();
        return false;
    }

    // 표시 영역 크기 : ImGui 좌표(창 좌표) 단위. 0이면 InvisibleButton이 assert하므로 최소 1
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size(std::max(available.x, 1.0f), std::max(available.y, 1.0f));

    // FBO 크기 맞추기 : 창 좌표 * 화면 배율 = 실제 픽셀 수
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    view.Resize(static_cast<int>(size.x * scale.x), static_cast<int>(size.y * scale.y));

    // 입력 영역 : 이미지 크기의 보이지 않는 버튼을 두고 그 위의 드래그/휠을 받음
    const ImVec2 imageMin = ImGui::GetCursorScreenPos();
    const ImVec2 imageMax(imageMin.x + size.x, imageMin.y + size.y);
    ImGui::InvisibleButton("##view_canvas", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    clicked = ImGui::IsItemActivated();

    // 결과 텍스처 표시 : 텍스처 좌표 v를 뒤집어서 붙임
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddImage(static_cast<ImTextureID>(view.GetOutputTexture()), imageMin, imageMax, ImVec2(0.0f, 1.0f),
                       ImVec2(1.0f, 0.0f));

    // 오버레이 글자 : 왼쪽 위에 뷰 이름과 크기, 왼쪽 아래에 진단용이 아니라는 문구
    const float lineHeight = ImGui::GetTextLineHeight();
    const ImVec2 labelPos(imageMin.x + 6.0f, imageMin.y + 4.0f);
    char label[96];
    std::snprintf(label, sizeof(label), "%s  %dx%d", view.GetName().c_str(), view.GetWidth(), view.GetHeight());
    drawList->AddText(labelPos, isActive ? ACTIVE_LABEL_COLOR : LABEL_COLOR, label);
    drawList->AddText(ImVec2(imageMin.x + 6.0f, imageMax.y - lineHeight - 4.0f), WARNING_COLOR,
                      "Not for diagnostic use");

    // 마우스 입력 -> 뷰 명령 : 왼쪽 드래그 회전, 오른쪽/가운데 드래그 이동, 휠 줌
    const ImGuiIO& io = ImGui::GetIO();
    if (active)
    {
        const float dx = io.MouseDelta.x * scale.x;
        const float dy = io.MouseDelta.y * scale.y;
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            view.Rotate(dx, dy);
        else if (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle))
            view.Pan(dx, dy);
    }
    if (hovered && io.MouseWheel != 0.0f)
        view.Zoom(std::pow(WHEEL_ZOOM_BASE, io.MouseWheel));

    ImGui::End();
    return true;
}
