#include "medical/measurement.h"

#include <gtest/gtest.h>

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstddef>

// 측정용 볼륨 : 20 * 20 * 4, 간격 0.5 * 2.0 * 3.0 mm, HU = i + 100 * k
static DicomVolume MakeVolume()
{
    DicomVolume volume;
    volume.Geometry.Dimensions = glm::ivec3(20, 20, 4);
    volume.Geometry.Spacing = glm::dvec3(0.5, 2.0, 3.0);
    volume.Voxels.resize(20 * 20 * 4);
    for (int k = 0; k < 4; ++k)
        for (int j = 0; j < 20; ++j)
            for (int i = 0; i < 20; ++i)
                volume.Voxels[VoxelOffset(volume.Geometry.Dimensions, glm::ivec3(i, j, k))] =
                    static_cast<std::int16_t>(i + 100 * k);
    return volume;
}

// 거리 : 가로 6칸(3 mm), 세로 2칸(4 mm)이면 5 mm. 복셀 수로 재면 6.3이 나와 틀림
TEST(MeasurementTest, DistanceUsesSpacing)
{
    const DicomVolume volume = MakeVolume();
    EXPECT_NEAR(MeasureDistance(volume.Geometry, glm::dvec3(2, 3, 1), glm::dvec3(8, 5, 1)), 5.0, 1e-12);
    EXPECT_NEAR(MeasureDistance(volume.Geometry, glm::dvec3(2, 3, 0), glm::dvec3(2, 3, 2)), 6.0, 1e-12);
}

// 사각형 ROI : 열 2~5, 행 3~4의 복셀 8개. HU 102, 103, 104, 105가 두 줄
TEST(MeasurementTest, RectangleStatistics)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    const auto stats = ComputeRoiStatistics(volume, plane, 1, MeasurementType::RECTANGLE_ROI, glm::dvec3(5.5, 4.5, 1),
                                            glm::dvec3(1.5, 2.5, 1));
    ASSERT_TRUE(stats.has_value());
    EXPECT_EQ(stats->Count, 8);
    EXPECT_NEAR(stats->Mean, 103.5, 1e-9);
    // 편차 -1.5, -0.5, 0.5, 1.5의 제곱 평균 = 1.25
    EXPECT_NEAR(stats->StdDev, std::sqrt(1.25), 1e-9);
    EXPECT_EQ(stats->Min, 102);
    EXPECT_EQ(stats->Max, 105);
    // 가로 4칸(2 mm) X 세로 2칸(4 mm)
    EXPECT_NEAR(stats->AreaMm2, 8.0, 1e-9);
}

// 타원 ROI : 모서리 복셀은 빠지고, 넓이는 원주율 X 반지름 두 개
TEST(MeasurementTest, EllipseExcludesCorners)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    // 중심 (10, 10), 반지름 1칸 : 가운데와 상하좌우 5개만 포함 (모서리까지의 거리는 약 1.41칸)
    const auto stats = ComputeRoiStatistics(volume, plane, 0, MeasurementType::ELLIPSE_ROI, glm::dvec3(9, 9, 0),
                                            glm::dvec3(11, 11, 0));
    ASSERT_TRUE(stats.has_value());
    EXPECT_EQ(stats->Count, 5);
    EXPECT_NEAR(stats->Mean, 10.0, 1e-9);
    EXPECT_NEAR(stats->AreaMm2, glm::pi<double>() * 0.5 * 2.0, 1e-9);
}

// 관상 ROI : 세로가 슬라이스 방향(k)이라 슬라이스마다 100씩 다른 HU가 섞임
TEST(MeasurementTest, CoronalRoiCrossesSlices)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::CORONAL);
    const auto stats = ComputeRoiStatistics(volume, plane, 7, MeasurementType::RECTANGLE_ROI, glm::dvec3(3.5, 7, 0.5),
                                            glm::dvec3(4.5, 7, 2.5));
    ASSERT_TRUE(stats.has_value());
    EXPECT_EQ(stats->Count, 2);
    EXPECT_EQ(stats->Min, 104);
    EXPECT_EQ(stats->Max, 204);
    // 가로 1칸(0.5 mm) X 세로 2칸(6 mm)
    EXPECT_NEAR(stats->AreaMm2, 3.0, 1e-9);
}

// 빈 ROI : 크기가 없거나 복셀 중심을 하나도 덮지 않으면 결과 없음
TEST(MeasurementTest, EmptyRoiReturnsNullopt)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    const auto measure = [&](const glm::dvec3& a, const glm::dvec3& b)
    { return ComputeRoiStatistics(volume, plane, 0, MeasurementType::RECTANGLE_ROI, a, b); };
    EXPECT_FALSE(measure(glm::dvec3(3, 3, 0), glm::dvec3(3, 5, 0)).has_value());
    EXPECT_FALSE(measure(glm::dvec3(3.1, 3.1, 0), glm::dvec3(3.9, 3.9, 0)).has_value());
}

// 측정 과정 : 시작 -> 끌기 -> 끝이면 남고, 클릭만 하면 버려짐
TEST(MeasurementTest, ListKeepsDraggedAndDropsClicked)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    MeasurementList list;

    list.Begin(volume, plane, 2, MeasurementType::DISTANCE, glm::dvec3(2, 3, 2));
    EXPECT_TRUE(list.IsDrawing());
    list.Update(volume, plane, glm::dvec3(8, 5, 2));
    list.Finish(volume);
    EXPECT_FALSE(list.IsDrawing());
    ASSERT_EQ(list.GetItems().size(), std::size_t{ 1 });
    EXPECT_NEAR(list.GetItems()[0].DistanceMm.value_or(0.0), 5.0, 1e-12);
    EXPECT_EQ(list.GetItems()[0].SliceIndex, 2);

    list.Begin(volume, plane, 2, MeasurementType::DISTANCE, glm::dvec3(2, 3, 2));
    list.Finish(volume);
    EXPECT_EQ(list.GetItems().size(), std::size_t{ 1 });

    list.Remove(list.GetItems()[0].Id);
    EXPECT_TRUE(list.GetItems().empty());
}

// HU 점 : 복셀 중심에 붙고, 클릭만 해도 남음
TEST(MeasurementTest, HuPointSnapsToVoxel)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    MeasurementList list;
    list.Begin(volume, plane, 3, MeasurementType::HU_POINT, glm::dvec3(6.6, 4.2, 3));
    list.Finish(volume);
    ASSERT_EQ(list.GetItems().size(), std::size_t{ 1 });
    EXPECT_EQ(list.GetItems()[0].End, glm::dvec3(7, 4, 3));
    EXPECT_EQ(list.GetItems()[0].HU.value_or(-1), 307);
}

// 단면 밖으로 끌기 : 끝점이 가장자리에서 멈춤 (가로 20칸 X 0.5 mm = 10 mm)
TEST(MeasurementTest, DragIsClampedToPlane)
{
    const DicomVolume volume = MakeVolume();
    const SlicePlane plane = MakeSlicePlane(volume.Geometry, SliceAxis::AXIAL);
    MeasurementList list;
    list.Begin(volume, plane, 0, MeasurementType::DISTANCE, glm::dvec3(-0.5, 5, 0));
    list.Update(volume, plane, glm::dvec3(500, 5, 0));
    list.Finish(volume);
    ASSERT_EQ(list.GetItems().size(), std::size_t{ 1 });
    EXPECT_NEAR(list.GetItems()[0].DistanceMm.value_or(0.0), 10.0, 1e-12);
}
