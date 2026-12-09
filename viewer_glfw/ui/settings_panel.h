#pragma once

#include <vector>

struct SceneSettings;
struct ViewerState;
class View;

// 설정 패널 그리기 : 장면 설정(SceneSettings)과 활성 뷰 설정을 ImGui 위젯으로 보여 주고 바꿈
void DrawSettingsPanel(SceneSettings& settings, std::vector<View>& views, ViewerState& state);
