#include "dicom_tasks.h"

#include "viewer_state.h"

#include "medical/slice_renderer.h"
#include "medical/slice_view.h"

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>

// 완료 확인 : future의 결과가 준비됐으면 true (기다리지 않음)
template <typename T>
static bool IsReady(const std::future<T>& future)
{
    using namespace std::chrono_literals;
    return future.valid() && future.wait_for(0ms) == std::future_status::ready;
}

// 가장 큰 시리즈 : 파일(슬라이스)이 가장 많은 시리즈 번호. 정찰 영상(localizer, 몇 장짜리)보다 본 영상을 먼저 고르기 위해
static int FindLargestSeries(const std::vector<DicomSeriesInfo>& seriesList)
{
    int best = -1;
    std::size_t bestCount = 0;
    for (std::size_t i = 0; i < seriesList.size(); ++i)
    {
        if (seriesList[i].FileNames.size() > bestCount)
        {
            bestCount = seriesList[i].FileNames.size();
            best = static_cast<int>(i);
        }
    }
    return best;
}

void UpdateDicomTasks(DicomTasks& tasks, ViewerState& state, SliceRenderer& sliceRenderer,
                      std::vector<SliceView>& sliceViews)
{
    const bool busy = tasks.ScanFuture.valid() || tasks.LoadFuture.valid();

    // 찾기 시작 : 다른 작업이 없을 때만
    if (state.ScanRequested && !busy)
    {
        state.ScanRequested = false;
        state.Scanning = true;
        state.StatusMessage = "Scanning " + state.DicomRoot.string() + " ...";
        tasks.ScanFuture = std::async(std::launch::async, FindDicomSeries, state.DicomRoot);
    }

    // 찾기 완료 : 목록을 받고 가장 큰 시리즈를 미리 고름
    if (IsReady(tasks.ScanFuture))
    {
        state.SeriesList = tasks.ScanFuture.get();
        state.Scanning = false;
        state.SelectedSeries = FindLargestSeries(state.SeriesList);
        state.StatusMessage = state.SeriesList.empty()
            ? "No DICOM series found"
            : "Found " + std::to_string(state.SeriesList.size()) + " series";
        if (tasks.AutoLoadAfterScan && state.SelectedSeries >= 0)
            state.LoadRequested = true;
        tasks.AutoLoadAfterScan = false;
    }

    // 읽기 시작 : 고른 시리즈를 백그라운드에서 읽음
    const bool validSelection =
        state.SelectedSeries >= 0 && static_cast<std::size_t>(state.SelectedSeries) < state.SeriesList.size();
    if (state.LoadRequested && !tasks.ScanFuture.valid() && !tasks.LoadFuture.valid() && validSelection)
    {
        state.LoadRequested = false;
        state.Loading = true;
        tasks.LoadProgress.store(0.0f);
        state.StatusMessage = "Loading series ...";
        DicomSeriesInfo series = state.SeriesList[static_cast<std::size_t>(state.SelectedSeries)];
        std::atomic<float>* progress = &tasks.LoadProgress;
        tasks.LoadFuture = std::async(std::launch::async, [series = std::move(series), progress]()
                                      { return LoadDicomSeries(series, progress); });
    }
    else if (state.LoadRequested && !validSelection)
    {
        state.LoadRequested = false;
    }

    // 읽기 완료 : 볼륨을 공유 포인터로 바꿔 단면 렌더러에 넘김 (텍스처 업로드는 여기, 즉 GL 스레드에서)
    if (IsReady(tasks.LoadFuture))
    {
        std::optional<DicomVolume> volume = tasks.LoadFuture.get();
        state.Loading = false;
        if (volume)
        {
            const bool uploaded =
                sliceRenderer.SetVolume(std::make_shared<const DicomVolume>(std::move(*volume)), sliceViews);
            state.StatusMessage = uploaded ? "Loaded" : "Failed to create the 3D texture (see console)";
        }
        else
        {
            state.StatusMessage = "Failed to load series (see console)";
        }
    }

    state.LoadProgress = tasks.LoadProgress.load();
}
