#pragma once

#include "medical/window_level.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// 볼륨 기하 정보 : 복셀 격자가 환자 좌표계(LPS, mm)의 어디에 어떤 방향으로 놓였는지
struct VolumeGeometry
{
    glm::ivec3 Dimensions = glm::ivec3(0);       // 복셀 개수 (x = 열 수 i, y = 행 수 j, z = 슬라이스 수 k)
    glm::dvec3 Spacing = glm::dvec3(1.0);        // 복셀 간격 mm (x = 열 간격, y = 행 간격, z = 슬라이스 간격)
    glm::dvec3 Origin = glm::dvec3(0.0);         // 복셀 (0, 0, 0) 중심의 LPS 좌표 mm (= 첫 슬라이스의 Image Position Patient)
    glm::dmat3 Direction = glm::dmat3(1.0);      // 열 0 = i가 늘어나는 방향, 열 1 = j 방향, 열 2 = k 방향 (LPS 단위 벡터)
};

// DICOM 볼륨 : 한 시리즈를 읽어 만든 3D HU 배열과 기하 정보, 표시에 필요한 태그 몇 개
struct DicomVolume
{
    VolumeGeometry Geometry;                     // 격자 크기와 환자 좌표계 배치
    std::vector<std::int16_t> Voxels;            // HU 값. 인덱스 = i + j * nx + k * nx * ny (x가 가장 빨리 변함)
    double RescaleSlope = 1.0;                   // (0028,1053) 저장값 -> HU 기울기 (첫 슬라이스 값, 기록용)
    double RescaleIntercept = 0.0;               // (0028,1052) 저장값 -> HU 절편 (첫 슬라이스 값, 기록용)
    std::optional<WindowLevel> DefaultWindow;    // (0028,1050/1051) 촬영 장비가 권장한 창. 없으면 std::nullopt
    std::string Modality;                        // (0008,0060) CT, MR …
    std::string SeriesDescription;               // (0008,103E) 시리즈 설명
};

// 복셀 인덱스 -> 배열 위치 : (i, j, k)를 Voxels 배열의 1차원 위치로 바꿈 (범위 검사는 하지 않음)
[[nodiscard]] std::size_t VoxelOffset(const glm::ivec3& dimensions, const glm::ivec3& index);

// 범위 검사 : 인덱스가 격자 안에 있으면 true
[[nodiscard]] bool IsInsideVolume(const glm::ivec3& dimensions, const glm::ivec3& index);

// 복셀 값 읽기 : 범위 밖이면 std::nullopt
[[nodiscard]] std::optional<std::int16_t> GetVoxel(const DicomVolume& volume, const glm::ivec3& index);
