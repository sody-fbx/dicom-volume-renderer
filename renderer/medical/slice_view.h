#pragma once

#include "gl/framebuffer.h"
#include "medical/slice_plane.h"

#include <glad/gl.h>

#include <glm/glm.hpp>

#include <filesystem>
#include <optional>
#include <string>

// 단면 뷰 : 2D 단면을 보는 화면 하나. mm 단위 2D 카메라(중심, 픽셀당 mm)와 결과를 담을 FBO를 가짐
class SliceView
{
public:
    // 단면 뷰 생성 : 보여 줄 단면 방향을 정하고 FBO를 만듬. 뷰 이름은 단면 방향 이름. FBO 생성에 실패하면 std::nullopt
    [[nodiscard]] static std::optional<SliceView> Create(SliceAxis axis);

    // 크기 변경 : FBO를 width * height 픽셀로 맞춤. 화면 맞춤이 예약돼 있으면 이때 맞춤
    void Resize(int width, int height);

    // 단면 크기 지정 : 보여 줄 단면의 가로/세로 길이(mm). 새 볼륨을 읽으면 SliceRenderer가 정해 주고, 화면 맞춤을 예약함
    void SetPlaneSize(const glm::vec2& sizeMm);

    // 카메라 명령 : 픽셀 단위 드래그량으로 이동, 배율로 확대/축소, 화면 맞춤
    void Pan(float dxPixels, float dyPixels);
    void Zoom(float factor);
    void ResetCamera();

    // 화면 픽셀 -> 단면 평면 좌표 : FBO 픽셀 (px, py)(왼쪽 위 원점, y 아래로 증가)가 가리키는 평면 위치(mm)
    [[nodiscard]] glm::vec2 PixelToPlane(float px, float py) const;

    // 단면 평면 좌표 -> 화면 픽셀 : PixelToPlane의 반대. 십자선과 측정을 화면 어디에 그릴지 구할 때 씀
    [[nodiscard]] glm::vec2 PlaneToScreen(const glm::vec2& planeMm) const;

    // 투영 행렬 : 단면 평면(mm)을 클립 좌표로 바꾸는 직교 투영. y를 뒤집어 평면 y가 화면 아래로 가게 함
    [[nodiscard]] glm::mat4 GetProjectionMatrix() const;

    [[nodiscard]] SliceAxis GetAxis() const { return axis; }
    [[nodiscard]] const std::string& GetName() const { return name; }
    [[nodiscard]] int GetWidth() const { return FBO.GetWidth(); }
    [[nodiscard]] int GetHeight() const { return FBO.GetHeight(); }
    [[nodiscard]] glm::vec2 GetPlaneSize() const { return planeSize; }
    [[nodiscard]] float GetMmPerPixel() const { return mmPerPixel; }

    // FBO 접근 : SliceRenderer가 여기에 그리고, 뷰어는 색 텍스처를 표시
    [[nodiscard]] const Framebuffer& GetFramebuffer() const { return FBO; }
    [[nodiscard]] GLuint GetOutputTexture() const { return FBO.GetColorTexture(); }

    // 뷰 스크린샷 : FBO를 읽어 PNG로 저장 (UI 없이 이 뷰만)
    [[nodiscard]] std::optional<std::filesystem::path> SaveScreenshot(const std::filesystem::path& directory) const;

private:
    SliceView(SliceAxis sliceAxis, Framebuffer framebuffer);

    // 화면 맞춤 : 단면 전체가 여백을 조금 두고 화면에 들어오도록 중심과 배율을 정함
    void FitToView();

    SliceAxis axis;
    std::string name;
    Framebuffer FBO;
    glm::vec2 planeSize = glm::vec2(1.0f);      // 단면 크기 mm
    glm::vec2 center = glm::vec2(0.5f);         // 화면 가운데가 보는 평면 위치 mm
    float mmPerPixel = 1.0f;                    // 화면 1픽셀이 평면 몇 mm인가 (작을수록 확대)
    bool fitPending = true;                     // 다음 Resize 때 화면 맞춤을 할지 (FBO 크기를 알아야 맞출 수 있음)
};
