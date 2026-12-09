#include "ui/dock_layout.h"

#include <imgui.h>
// imgui_internal.h : DockBuilder* 함수가 들어 있는 ImGui 내부 헤더
#include <imgui_internal.h>

#include <cstddef>
#include <iterator>

// 설정 패널 너비 : 메인 창 너비에 대한 비율
constexpr float SETTINGS_WIDTH_RATIO = 0.24f;

void DrawDockSpace(const std::vector<std::string>& viewNames, const char* settingsWindowName)
{
    // 도킹 공간 : 메인 뷰포트(GLFW 창) 전체를 덮는 도킹 노드. 반환값은 그 노드의 ID
    const ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    // 기본 배치 : 노드가 아직 없을 때(첫 프레임)만 나누고 창을 꽂음
    if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr)
    {
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

        // 노드 나누기 : 오른쪽 설정 패널 | 왼쪽 뷰 영역 -> 위/아래 -> 각각 왼쪽/오른쪽
        ImGuiID viewArea = 0;
        ImGuiID settingsNode = 0;
        ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, SETTINGS_WIDTH_RATIO, &settingsNode, &viewArea);
        ImGuiID topRow = 0;
        ImGuiID bottomRow = 0;
        ImGui::DockBuilderSplitNode(viewArea, ImGuiDir_Up, 0.5f, &topRow, &bottomRow);
        ImGuiID topLeft = 0;
        ImGuiID topRight = 0;
        ImGui::DockBuilderSplitNode(topRow, ImGuiDir_Left, 0.5f, &topLeft, &topRight);
        ImGuiID bottomLeft = 0;
        ImGuiID bottomRight = 0;
        ImGui::DockBuilderSplitNode(bottomRow, ImGuiDir_Left, 0.5f, &bottomLeft, &bottomRight);

        // 창 꽂기 : 창 이름으로 노드를 지정. 창이 아직 Begin되지 않았어도 이름만으로 예약됨
        const ImGuiID cells[] = { topLeft, topRight, bottomLeft, bottomRight };
        for (std::size_t i = 0; i < viewNames.size() && i < std::size(cells); ++i)
            ImGui::DockBuilderDockWindow(viewNames[i].c_str(), cells[i]);
        ImGui::DockBuilderDockWindow(settingsWindowName, settingsNode);
        ImGui::DockBuilderFinish(dockspaceId);
    }

    // 도킹 공간 제출 : 매 프레임 불러야 도킹 노드와 그 안의 창이 유지됨
    ImGui::DockSpaceOverViewport(dockspaceId, viewport);
}
