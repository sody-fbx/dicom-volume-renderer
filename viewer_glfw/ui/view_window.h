#pragma once

class View;

// 뷰 창 그리기 : View의 결과 텍스처를 ImGui 창에 채워 그리고, 그 위의 마우스 입력을 View 명령으로 바꿈
// 반환값: 창이 화면에 보이면 true (도킹 탭 뒤에 가려졌거나 접혔으면 false. 이번 프레임에 그 뷰는 렌더링하지 않아도 됨)
// clicked: 이번 프레임에 이 뷰를 클릭했으면 true로 바뀜 (활성 뷰 전환용)
bool DrawViewWindow(View& view, bool isActive, bool& clicked);
