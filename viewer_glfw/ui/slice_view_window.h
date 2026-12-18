#pragma once

class SliceRenderer;
class SliceView;
struct ViewerState;

// 단면 뷰 창 그리기 : SliceView의 결과를 ImGui 창에 채워 그리고, 마우스 입력을 단면/카메라 명령으로 바꾸고, 오버레이(십자선, 측정, 방향 글자, 단면 번호, W/L, 커서 위치의 HU)를 그림
// 반환값과 clicked의 뜻은 DrawViewWindow와 같음
bool DrawSliceViewWindow(SliceView& view, SliceRenderer& renderer, ViewerState& state, bool isActive, bool& clicked);
