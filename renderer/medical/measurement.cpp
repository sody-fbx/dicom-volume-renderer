#include "medical/measurement.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// 최소 측정 크기 : 가장 작은 복셀 간격에 대한 비율. 이보다 짧게 끌면 클릭으로 보고 버림
constexpr double MIN_DRAG_VOXEL_RATIO = 0.5;

double MeasureDistance(const VolumeGeometry& geometry, const glm::dvec3& startVoxel, const glm::dvec3& endVoxel)
{
    return glm::distance(IndexToPatient(geometry, startVoxel), IndexToPatient(geometry, endVoxel));
}

// 단면 안으로 제한 : 단면 밖으로 끌어도 가장자리에서 멈추게 함 (첫 칸의 바깥 모서리 -0.5 ~ 마지막 칸의 바깥 모서리 N - 0.5)
static glm::dvec3 ClampToPlane(const SlicePlane& plane, const glm::dvec3& voxel)
{
    glm::dvec3 clamped = voxel;
    clamped[plane.ColumnAxis] = std::clamp(voxel[plane.ColumnAxis], -0.5, plane.PixelCount.x - 0.5);
    clamped[plane.RowAxis] = std::clamp(voxel[plane.RowAxis], -0.5, plane.PixelCount.y - 0.5);
    return clamped;
}

std::optional<RoiStatistics> ComputeRoiStatistics(const DicomVolume& volume, const SlicePlane& plane, int sliceIndex,
                                                  MeasurementType shape, const glm::dvec3& cornerA,
                                                  const glm::dvec3& cornerB)
{
    // 도형의 중심과 반지름 : 복셀 단위 (가로 = 열 축, 세로 = 행 축)
    const glm::dvec2 a(cornerA[plane.ColumnAxis], cornerA[plane.RowAxis]);
    const glm::dvec2 b(cornerB[plane.ColumnAxis], cornerB[plane.RowAxis]);
    const glm::dvec2 center = (a + b) * 0.5;
    const glm::dvec2 radius = glm::abs(b - a) * 0.5;
    if (radius.x <= 0.0 || radius.y <= 0.0)
        return std::nullopt;

    // 검사할 범위 : 도형을 감싸는 사각형 안의 복셀만 봄
    const int firstColumn = std::max(static_cast<int>(std::ceil(center.x - radius.x)), 0);
    const int lastColumn = std::min(static_cast<int>(std::floor(center.x + radius.x)), plane.PixelCount.x - 1);
    const int firstRow = std::max(static_cast<int>(std::ceil(center.y - radius.y)), 0);
    const int lastRow = std::min(static_cast<int>(std::floor(center.y + radius.y)), plane.PixelCount.y - 1);

    // 합계 모으기 : 개수, 합, 제곱의 합, 최소, 최대
    RoiStatistics stats;
    std::int64_t sum = 0;
    std::int64_t sumOfSquares = 0;
    for (int row = firstRow; row <= lastRow; ++row)
    {
        for (int column = firstColumn; column <= lastColumn; ++column)
        {
            // 타원 판정 : 중심에서 떨어진 거리를 반지름으로 나눠 반지름 1인 원으로 바꾼 뒤 비교
            if (shape == MeasurementType::ELLIPSE_ROI)
            {
                const glm::dvec2 unit = (glm::dvec2(column, row) - center) / radius;
                if (glm::dot(unit, unit) > 1.0)
                    continue;
            }

            glm::ivec3 index(0);
            index[plane.ColumnAxis] = column;
            index[plane.RowAxis] = row;
            index[plane.NormalAxis] = sliceIndex;
            const std::optional<std::int16_t> voxel = GetVoxel(volume, index);
            if (!voxel)
                continue;

            const int hu = *voxel;
            stats.Min = stats.Count == 0 ? hu : std::min(stats.Min, hu);
            stats.Max = stats.Count == 0 ? hu : std::max(stats.Max, hu);
            sum += hu;
            sumOfSquares += static_cast<std::int64_t>(hu) * hu;
            ++stats.Count;
        }
    }
    if (stats.Count == 0)
        return std::nullopt;

    // 평균과 표준편차 : 분산 = (제곱의 평균) - (평균의 제곱), 표준편차 = 분산의 제곱근
    const double count = static_cast<double>(stats.Count);
    stats.Mean = static_cast<double>(sum) / count;
    const double variance = static_cast<double>(sumOfSquares) / count - stats.Mean * stats.Mean;
    stats.StdDev = std::sqrt(std::max(variance, 0.0));

    // 넓이 : 반지름을 mm로 바꿔 도형 공식으로 계산 (사각형 = 가로 X 세로, 타원 = 원주율 X 가로 반지름 X 세로 반지름)
    const glm::dvec2 radiusMm = radius * plane.PixelSpacing;
    stats.AreaMm2 = shape == MeasurementType::ELLIPSE_ROI ? glm::pi<double>() * radiusMm.x * radiusMm.y
                                                          : 4.0 * radiusMm.x * radiusMm.y;
    return stats;
}

void MeasurementList::Begin(const DicomVolume& volume, const SlicePlane& plane, int sliceIndex, MeasurementType type,
                            const glm::dvec3& voxel)
{
    Measurement item;
    item.Id = nextId++;
    item.Type = type;
    item.Axis = plane.Axis;
    item.SliceIndex = sliceIndex;
    item.Start = ClampToPlane(plane, voxel);
    items.push_back(item);
    drawing = true;
    Update(volume, plane, voxel);
}

void MeasurementList::Update(const DicomVolume& volume, const SlicePlane& plane, const glm::dvec3& voxel)
{
    if (!drawing)
        return;
    Measurement& item = items.back();
    item.End = ClampToPlane(plane, voxel);
    item.End[plane.NormalAxis] = item.SliceIndex;
    item.Start[plane.NormalAxis] = item.SliceIndex;

    // HU 점 : 커서를 덮고 있는 복셀의 중심으로 맞춤
    if (item.Type == MeasurementType::HU_POINT)
    {
        item.End = glm::floor(item.End + 0.5);
        item.End[plane.ColumnAxis] = std::min(item.End[plane.ColumnAxis], plane.PixelCount.x - 1.0);
        item.End[plane.RowAxis] = std::min(item.End[plane.RowAxis], plane.PixelCount.y - 1.0);
        item.Start = item.End;
    }
    Evaluate(item, volume, plane);
}

void MeasurementList::Finish(const DicomVolume& volume)
{
    if (!drawing)
        return;
    drawing = false;

    // 빈 측정 버리기 : 거의 끌지 않았거나 ROI 안에 복셀이 없으면 실수로 누른 것으로 봄
    const Measurement& item = items.back();
    const glm::dvec3& spacing = volume.Geometry.Spacing;
    const double minimumMm = std::min({ spacing.x, spacing.y, spacing.z }) * MIN_DRAG_VOXEL_RATIO;
    const bool isPoint = item.Type == MeasurementType::HU_POINT;
    const bool isRoi = item.Type == MeasurementType::ELLIPSE_ROI || item.Type == MeasurementType::RECTANGLE_ROI;
    if ((!isPoint && MeasureDistance(volume.Geometry, item.Start, item.End) < minimumMm) || (isRoi && !item.Roi))
        items.pop_back();
}

void MeasurementList::Evaluate(Measurement& item, const DicomVolume& volume, const SlicePlane& plane)
{
    switch (item.Type)
    {
    case MeasurementType::DISTANCE:
        item.DistanceMm = MeasureDistance(volume.Geometry, item.Start, item.End);
        break;
    case MeasurementType::HU_POINT:
        if (const std::optional<std::int16_t> hu = GetVoxel(volume, glm::ivec3(item.End)); hu)
            item.HU = *hu;
        break;
    case MeasurementType::ELLIPSE_ROI:
    case MeasurementType::RECTANGLE_ROI:
        item.Roi = ComputeRoiStatistics(volume, plane, item.SliceIndex, item.Type, item.Start, item.End);
        break;
    }
}

void MeasurementList::Remove(int id)
{
    // 하나 지우기 : 번호가 같은 측정을 목록에서 뺌
    items.erase(std::remove_if(items.begin(), items.end(), [id](const Measurement& item) { return item.Id == id; }),
                items.end());
    drawing = false;
}

void MeasurementList::RemoveLast()
{
    if (!items.empty())
        items.pop_back();
    drawing = false;
}

void MeasurementList::Clear()
{
    items.clear();
    drawing = false;
}
