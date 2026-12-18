#pragma once

#include "medical/dicom_volume.h"
#include "medical/slice_plane.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <vector>

// 측정 종류 : 단면 위에 그릴 수 있는 측정 도구
enum class MeasurementType
{
	DISTANCE,       // 두 점 사이 거리 (mm)
    HU_POINT,       // 복셀 하나의 HU
    ELLIPSE_ROI,    // 타원 안의 HU 통계와 면적
    RECTANGLE_ROI   // 사각형 안의 HU 통계와 면적
};

// ROI 통계 : 관심 영역(Region of Interest) 안에 중심이 들어온 복셀들의 HU 요약
struct RoiStatistics
{
    std::int64_t Count = 0;
    double Mean = 0.0;
    double StdDev = 0.0;
    int Min = 0;
    int Max = 0;
    // 도형의 넓이 mm^2 (복셀 개수가 아니라 그린 도형으로 계산)
    double AreaMm2 = 0.0;
};

// 측정 하나 : 어느 단면의 어디에 그렸는지와 계산된 결과
struct Measurement
{
    int Id = 0;
    MeasurementType Type = MeasurementType::DISTANCE;
    // 측정이 놓인 단면
    SliceAxis Axis = SliceAxis::AXIAL;
    int SliceIndex = 0;
    // 시작점과 끝점 (실수 복셀 번호. ROI는 마주 보는 두 모서리, HU_POINT는 둘이 같음)
    glm::dvec3 Start = glm::dvec3(0.0);
    glm::dvec3 End = glm::dvec3(0.0);
    // 결과
    std::optional<double> DistanceMm;
    std::optional<int> HU;
    std::optional<RoiStatistics> Roi;
};

// 거리 계산 : 두 복셀 위치 사이의 실제 거리 mm
[[nodiscard]] double MeasureDistance(const VolumeGeometry& geometry, const glm::dvec3& startVoxel, const glm::dvec3& endVoxel);

// ROI 통계 계산 : 마주 보는 두 모서리가 만드는 사각형(또는 그 안에 꽉 차는 타원)에 중심이 든 복셀의 HU 통계. 복셀이 하나도 없으면 std::nullopt
// shape : ELLIPSE_ROI 또는 RECTANGLE_ROI
[[nodiscard]] std::optional<RoiStatistics> ComputeRoiStatistics(const DicomVolume& volume, const SlicePlane& plane,
                                                                int sliceIndex, MeasurementType shape,
                                                                const glm::dvec3& cornerA, const glm::dvec3& cornerB);

// 측정 목록 : 측정을 그리는 과정(시작, 끌기, 끝)과 완성된 측정들을 관리
class MeasurementList
{
public:
    // 측정 시작 : plane의 sliceIndex번 단면 위 voxel에서 새 측정을 시작하고 목록에 넣음
    void Begin(const DicomVolume& volume, const SlicePlane& plane, int sliceIndex, MeasurementType type,
               const glm::dvec3& voxel);

    // 측정 갱신 : 그리는 중인 측정의 끝점을 옮기고 결과를 다시 계산
    void Update(const DicomVolume& volume, const SlicePlane& plane, const glm::dvec3& voxel);

    // 측정 끝 : 그리기를 마침. 끌지 않고 클릭만 해서 크기가 없는 측정은 버림
    void Finish(const DicomVolume& volume);

    // 삭제 : 번호로 하나, 마지막 하나, 전부
    void Remove(int id);
    void RemoveLast();
    void Clear();

    [[nodiscard]] const std::vector<Measurement>& GetItems() const { return items; }
    [[nodiscard]] bool IsDrawing() const { return drawing; }

private:
    // 결과 계산 : 종류에 맞는 값(거리, HU, ROI 통계)을 채움
    static void Evaluate(Measurement& item, const DicomVolume& volume, const SlicePlane& plane);

    std::vector<Measurement> items;
    int nextId = 1;
    bool drawing = false;
};
