#pragma once

// 뷰어 상태 : 렌더러 설정이 아닌 "뷰어 자신"의 상태 (어느 뷰를 조작 중인지, 이번 프레임에 할 일)
struct ViewerState
{
    int ActiveView = 0;                     // 마지막으로 클릭한 뷰 번호. R키 초기화, 뷰 설정 패널, 뷰 스크린샷의 대상
    bool WindowScreenshotRequested = false; // F12 : 창 전체(UI 포함)를 PNG로 저장
    bool ViewScreenshotRequested = false;   // Shift+F12 또는 패널 버튼 : 활성 뷰의 FBO만 PNG로 저장
    bool ResetViewRequested = false;        // R : 활성 뷰의 카메라 초기화
    bool DrawWithoutVAOTest = false;        // F2 : VAO 없이 한 번 그려서 Debug 출력 확인
};
