#pragma once

#include "medical/dicom_volume.h"

#include <atomic>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// DICOM 시리즈 정보 : 폴더를 훑어 찾은 시리즈 하나 (아직 픽셀은 읽지 않음)
struct DicomSeriesInfo
{
    std::string SeriesId;                    // ITK가 만든 시리즈 구분 문자열 (Series Instance UID + 행/열 수 등 세부 정보)
    std::filesystem::path Directory;         // 첫 파일이 있는 폴더 (목록 표시용)
    std::vector<std::string> FileNames;      // 슬라이스 파일 경로. GDCM이 Image Position Patient 기준으로 정렬한 순서
    std::string Modality;                    // (0008,0060) CT, MR …
    std::string SeriesDescription;           // (0008,103E) 시리즈 설명
};

// DICOM 시리즈 찾기 : root 아래(하위 폴더 포함)의 DICOM 파일을 시리즈별로 묶음. 하나도 없거나 실패하면 빈 목록
[[nodiscard]] std::vector<DicomSeriesInfo> FindDicomSeries(const std::filesystem::path& root);

// DICOM 시리즈 읽기 : 시리즈의 모든 슬라이스를 읽어 HU 볼륨과 기하 정보를 만듬. 실패하면 std::nullopt
// progress : nullptr가 아니면 읽는 동안 0~1 진행률을 써 넣음. 다른 스레드(UI)가 읽으므로 std::atomic이다
[[nodiscard]] std::optional<DicomVolume> LoadDicomSeries(const DicomSeriesInfo& series,
                                                         std::atomic<float>* progress = nullptr);
