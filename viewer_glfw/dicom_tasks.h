#pragma once

#include "medical/dicom_loader.h"
#include "medical/dicom_volume.h"

#include <atomic>
#include <future>
#include <optional>
#include <vector>

struct ViewerState;
class SliceRenderer;
class SliceView;

// DICOM 백그라운드 작업 : 시리즈 찾기와 읽기를 다른 스레드에서 돌리고, 끝나면 결과를 받음
struct DicomTasks
{
    std::future<std::vector<DicomSeriesInfo>> ScanFuture;   // 진행 중인 시리즈 찾기 (valid()이면 진행 중이거나 결과 대기)
    std::future<std::optional<DicomVolume>> LoadFuture;     // 진행 중인 시리즈 읽기
    std::atomic<float> LoadProgress{ 0.0f };                // 읽기 진행률 (백그라운드가 쓰고 UI가 읽음)
    bool AutoLoadAfterScan = false;                         // 찾기가 끝나면 가장 큰 시리즈를 바로 읽을지 (명령줄로 폴더를 준 경우)
};

// DICOM 작업 갱신 : 요청이 있으면 작업을 시작하고, 끝난 작업의 결과를 반영 (렌더 루프에서 프레임마다 한 번)
void UpdateDicomTasks(DicomTasks& tasks, ViewerState& state, SliceRenderer& sliceRenderer,
                      std::vector<SliceView>& sliceViews);
