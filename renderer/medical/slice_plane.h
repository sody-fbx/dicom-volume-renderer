#pragma once

#include "medical/dicom_volume.h"
#include "medical/volume_geometry.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>

// 단면 방향 : 몸을 자르는 세 방향. 값은 배열 번호로도 씀
enum class SliceAxis
{
    AXIAL,      // 축상 : 몸을 위아래로 나눔 (위에서 본 가로 단면)
    CORONAL,    // 관상 : 몸을 앞뒤로 나눔 (정면에서 본 단면)
    SAGITTAL    // 시상 : 몸을 좌우로 나눔 (옆에서 본 단면)
};

// 단면 방향 목록 : 세 방향을 차례로 처리할 때 씀
inline constexpr std::array<SliceAxis, 3> SLICE_AXES{ SliceAxis::AXIAL, SliceAxis::CORONAL, SliceAxis::SAGITTAL };

// 배열 번호 : 단면 방향을 0, 1, 2로 바꿈
[[nodiscard]] constexpr std::size_t AxisIndex(SliceAxis axis)
{
    return static_cast<std::size_t>(axis);
}

// 단면 방향 이름 : 화면과 로그에 쓰는 이름
[[nodiscard]] constexpr const char* AxisName(SliceAxis axis)
{
    constexpr std::array<const char*, 3> NAMES{ "Axial", "Coronal", "Sagittal" };
    return NAMES[AxisIndex(axis)];
}

// 십자선이 나타내는 단면 : 한 뷰에 그린 세로선과 가로선이 각각 어느 단면의 위치인지
struct CrosshairAxes
{
    SliceAxis Vertical;
    SliceAxis Horizontal;
};

// 십자선 단면 조회 : 축상 뷰라면 세로선 = 시상 단면, 가로선 = 관상 단면
[[nodiscard]] constexpr CrosshairAxes GetCrosshairAxes(SliceAxis axis)
{
    switch (axis)
    {
    case SliceAxis::CORONAL: return { SliceAxis::SAGITTAL, SliceAxis::AXIAL };
    case SliceAxis::SAGITTAL: return { SliceAxis::CORONAL, SliceAxis::AXIAL };
    default: return { SliceAxis::SAGITTAL, SliceAxis::CORONAL };
    }
}

// 단면 평면 : 한 방향의 단면이 복셀 격자의 어느 축을 화면 가로/세로에 놓는지, 크기와 간격은 얼마인지
struct SlicePlane
{
    SliceAxis Axis = SliceAxis::AXIAL;
    // 복셀 축 번호
	int ColumnAxis = 0;         // 화면 가로(0 = i)
	int RowAxis = 1;            // 화면 세로(1 = j)
	int NormalAxis = 2;         // 단면을 넘기는 방향(2 = k)

    SliceFlip Flip;             //표준 방향으로 보이게 뒤집을 축

	glm::ivec2 PixelCount = glm::ivec2(1);          // 화면 가로/세로의 복셀 수
	glm::dvec2 PixelSpacing = glm::dvec2(1.0);      // 화면 가로/세로의 복셀 간격(mm)
	int SliceCount = 1;                             // 단면을 넘기는 방향의 복셀 수
    
	glm::dvec3 ScreenRight = glm::dvec3(1.0, 0.0, 0.0);     // 화면 오른쪽이 가리키는 환자 좌표 방향
	glm::dvec3 ScreenDown = glm::dvec3(0.0, 1.0, 0.0);      // 화면 아래쪽이 가리키는 환자 좌표 방향
};

// 단면 평면 만들기 : 볼륨의 방향 행렬을 보고 axis 단면에 쓸 복셀 축과 뒤집기를 정함
[[nodiscard]] SlicePlane MakeSlicePlane(const VolumeGeometry& geometry, SliceAxis axis);

// 단면 크기 : 가로/세로 길이 mm
[[nodiscard]] glm::dvec2 GetPlaneSize(const SlicePlane& plane);

// 평면 위치 -> 복셀 위치 : 단면의 왼쪽 위 모서리에서 잰 위치(mm)를 실수 복셀 번호로 바꿈 (복셀 중심이 정수)
[[nodiscard]] glm::dvec3 PlaneToVoxel(const SlicePlane& plane, const glm::dvec2& planeMm, int sliceIndex);

// 평면 위치 -> 복셀 번호 : 그 위치를 덮고 있는 복셀의 정수 번호 (범위 검사는 하지 않음)
[[nodiscard]] glm::ivec3 PlaneToVoxelIndex(const SlicePlane& plane, const glm::dvec2& planeMm, int sliceIndex);

// 복셀 위치 -> 평면 위치 : PlaneToVoxel의 반대. 단면을 넘기는 방향의 값은 버림
[[nodiscard]] glm::dvec2 VoxelToPlane(const SlicePlane& plane, const glm::dvec3& voxel);

// 단면 텍스처 좌표 틀 : 3D 텍스처 안에 놓인 단면 사각형. 왼쪽 위 모서리와 가로, 세로 벡터
struct SliceTextureFrame
{
    glm::vec3 Origin = glm::vec3(0.0f);
    glm::vec3 Right = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 Down = glm::vec3(0.0f, 1.0f, 0.0f);
};

// 텍스처 좌표 틀 만들기 : sliceIndex번 단면이 3D 텍스처의 어디에 놓이는지 계산
[[nodiscard]] SliceTextureFrame MakeSliceTextureFrame(const SlicePlane& plane, int sliceIndex);
