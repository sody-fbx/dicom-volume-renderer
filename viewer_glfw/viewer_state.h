#pragma once

#include "medical/dicom_loader.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// 뷰 종류 : 활성 뷰가 단면 뷰인지 3D 장면 뷰인지 (R키 초기화, 뷰 스크린샷, 패널의 뷰 설정 대상)
enum class ViewKind
{
    SLICE,          // 단면 뷰 (축상, 관상, 시상)
    SCENE           // 조명 테스트 장면 뷰 (3D)
};

// 마우스 도구 : 단면 뷰에서 왼쪽 버튼이 하는 일 (1~6 키 또는 패널에서 고름)
enum class MouseTool
{
    WINDOW_LEVEL,
    CROSSHAIR,
    DISTANCE,
    HU_POINT,
    ELLIPSE_ROI,
    RECTANGLE_ROI
};

// 마우스 도구 개수 : 1~6 키를 도구 번호로 바꿀 때 범위 검사에 씀
constexpr int MOUSE_TOOL_COUNT = 6;

// 뷰어 상태 : 렌더러 설정이 아닌 "뷰어 자신"의 상태 (어느 뷰를 조작 중인지, 이번 프레임에 할 일, DICOM 찾기/읽기 진행 상황)
struct ViewerState
{
    ViewKind ActiveKind = ViewKind::SLICE;  // 마지막으로 클릭한 뷰의 종류
    std::size_t ActiveSliceView = 0;        // 마지막으로 클릭한 단면 뷰 번호 (장면 뷰가 활성일 때도 남아 있어서 화살표 키가 이 단면을 넘김)

    // 단면 뷰 도구
	MouseTool SliceTool = MouseTool::WINDOW_LEVEL;  // 1~6 키 또는 패널에서 고른 도구
	std::optional<MouseTool> DragTool;              // 왼쪽 버튼을 누른 순간의 도구 (누르고 있지 않으면 std::nullopt)
    bool RemoveLastMeasurementRequested = false;    // Delete : 마지막 측정 지우기

    bool WindowScreenshotRequested = false;         // F12 : 창 전체(UI 포함)를 PNG로 저장
    bool ViewScreenshotRequested = false;           // Shift+F12 또는 패널 버튼 : 활성 뷰의 FBO만 PNG로 저장
    bool ResetViewRequested = false;                // R : 활성 뷰의 카메라 초기화
    bool DrawWithoutVAOTest = false;                // F2 : VAO 없이 한 번 그려서 Debug 출력 확인
    int SliceStepRequested = 0;                     // 위/아래 화살표, PageUp/PageDown : 이번 프레임에 움직일 단면 수

    // DICOM 찾기/읽기
    std::filesystem::path DicomRoot;            // 시리즈를 찾을 폴더 (명령줄 인수 또는 resources/dicom)
    std::vector<DicomSeriesInfo> SeriesList;    // 찾은 시리즈 목록
    int SelectedSeries = -1;                    // 목록에서 고른 시리즈 번호 (-1 = 없음)
    bool ScanRequested = false;                 // 패널의 Scan 버튼 : 시리즈 다시 찾기
    bool LoadRequested = false;                 // 패널의 Load 버튼 : 고른 시리즈 읽기
    bool Scanning = false;                      // 백그라운드에서 찾는 중
    bool Loading = false;                       // 백그라운드에서 읽는 중
    float LoadProgress = 0.0f;                  // 읽기 진행률 0~1
    std::string StatusMessage;                  // 패널에 보여 줄 마지막 상태 문구
};
