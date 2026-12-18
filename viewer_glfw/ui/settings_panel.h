#pragma once

#include <vector>

struct SceneSettings;
struct ViewerState;
class SliceRenderer;
class SliceView;
class View;

// 설정 패널 그리기 : DICOM 시리즈 찾기/읽기, 단면 설정(SliceSettings), 마우스 도구와 측정 목록, 활성 뷰 설정, 3D 테스트 장면 설정(SceneSettings)을 ImGui 위젯으로 보여 주고 바꿈
void DrawSettingsPanel(SceneSettings& sceneSettings, View& sceneView, SliceRenderer& sliceRenderer,
                       std::vector<SliceView>& sliceViews, ViewerState& state);
