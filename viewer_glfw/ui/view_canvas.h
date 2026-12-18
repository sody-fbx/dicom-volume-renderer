#pragma once

#include <imgui.h>

#include <optional>

// 뷰 캔버스 : 뷰 하나를 그릴 ImGui 창의 표시 영역과 그 위의 마우스 상태
struct ViewCanvas
{
    ImVec2 Min;             // 표시 영역 왼쪽 위 (화면 좌표)
    ImVec2 Max;             // 표시 영역 오른쪽 아래 (화면 좌표)
    ImVec2 Scale;           // 창 좌표 -> 프레임버퍼 픽셀 배율 (화면 배율)
    bool Hovered = false;   // 커서가 표시 영역 위에 있음
    bool Active = false;    // 표시 영역을 누르고 있음 (드래그 중)
    bool Clicked = false;   // 이번 프레임에 눌렀음 (활성 뷰 전환용)

    // FBO 크기 : 표시 영역 크기 * 화면 배율 (픽셀)
    [[nodiscard]] int PixelWidth() const { return static_cast<int>((Max.x - Min.x) * Scale.x); }
    [[nodiscard]] int PixelHeight() const { return static_cast<int>((Max.y - Min.y) * Scale.y); }

    // 커서 위치 : 표시 영역 왼쪽 위 기준 FBO 픽셀 좌표 (y는 아래로 증가)
    [[nodiscard]] ImVec2 MousePixel() const;

    // FBO 픽셀 -> 화면 좌표 : 코어가 준 픽셀 위치에 ImGui로 선과 글자를 그릴 때 씀 (MousePixel의 반대)
    [[nodiscard]] ImVec2 PixelToScreen(float px, float py) const;
};

// 뷰 캔버스 시작 : 여백 없는 ImGui 창을 열고, 표시 영역 전체에 입력용 InvisibleButton을 깜
// 창이 보이지 않으면(탭 뒤, 접힘) ImGui::End()까지 하고 std::nullopt. 값이 있으면 다 쓴 뒤 EndViewCanvas()를 불러야 함
[[nodiscard]] std::optional<ViewCanvas> BeginViewCanvas(const char* windowName);

// 뷰 캔버스 끝 : BeginViewCanvas가 연 창을 닫음
void EndViewCanvas();

// 뷰 결과 표시 : FBO 색 텍스처를 표시 영역에 v를 뒤집어 붙임
void DrawViewTexture(const ViewCanvas& canvas, unsigned int textureId);

// 그림자 글자 : 검은 그림자를 1픽셀 아래/오른쪽에 깔고 글자를 씀 (밝은 영상 위에서도 읽히게)
void DrawShadowedText(const ImVec2& position, ImU32 color, const char* text);

// 진단용 아님 문구 : 표시 영역 왼쪽 아래에 "Not for diagnostic use"
void DrawDiagnosticWarning(const ViewCanvas& canvas);
