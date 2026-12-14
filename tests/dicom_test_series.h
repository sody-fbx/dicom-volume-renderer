#pragma once

#include <glm/glm.hpp>

#include <filesystem>
#include <string>

// 합성 CT 시리즈 설정 : 테스트용 가짜 DICOM 시리즈의 크기, 간격, 위치, Rescale 값
struct SyntheticSeriesSpec
{
    int Columns = 8;                                        // 열 수 (x, i)
    int Rows = 6;                                           // 행 수 (y, j)
    int Slices = 5;                                         // 슬라이스 수 (z, k)
    glm::dvec3 Spacing = glm::dvec3(0.75, 0.5, 2.5);        // 열 간격, 행 간격, 슬라이스 간격 (mm)
    glm::dvec3 Origin = glm::dvec3(-100.0, -50.0, 30.0);    // 첫 슬라이스 첫 픽셀의 LPS 위치 (mm)
    double RescaleIntercept = -1024.0;                      // HU = 저장값 + 절편
    bool ReverseFileNames = true;                           // true이면 위치가 낮은 슬라이스일수록 파일 이름이 뒤에 옴
};

// 합성 HU 값 : 복셀 (i, j, k)의 정답 HU (테스트가 읽은 값과 비교)
[[nodiscard]] int SyntheticHU(int i, int j, int k);

// 합성 시리즈 쓰기 : directory에 슬라이스마다 DICOM 파일 하나씩 씀. 실패하면 false
[[nodiscard]] bool WriteSyntheticSeries(const std::filesystem::path& directory, const SyntheticSeriesSpec& spec);
