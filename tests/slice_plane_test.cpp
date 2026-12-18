#include "medical/slice_plane.h"

#include <gtest/gtest.h>

// 십자선 단면 조회는 컴파일 시간에도 계산됨
static_assert(GetCrosshairAxes(SliceAxis::AXIAL).Vertical == SliceAxis::SAGITTAL);
static_assert(GetCrosshairAxes(SliceAxis::SAGITTAL).Vertical == SliceAxis::CORONAL);

// Pancreas-CT와 같은 저장 방향 : 축마다 개수와 간격이 다르고, 행(j)은 뒤에서 앞으로, 슬라이스(k)는 머리에서 발로 저장된 축상 CT
static VolumeGeometry MakePancreasLikeGeometry()
{
    VolumeGeometry geometry;
    geometry.Dimensions = glm::ivec3(8, 6, 5);
    geometry.Spacing = glm::dvec3(0.5, 2.0, 3.0);
    geometry.Origin = glm::dvec3(-10.0, 20.0, -30.0);
    geometry.Direction = glm::dmat3(glm::dvec3(1, 0, 0), glm::dvec3(0, -1, 0), glm::dvec3(0, 0, -1));
    return geometry;
}

// 시상으로 찍은 시리즈 : i = 앞->뒤, j = 머리->발, k = 오른쪽->왼쪽
static VolumeGeometry MakeSagittalAcquisition()
{
    VolumeGeometry geometry;
    geometry.Dimensions = glm::ivec3(8, 6, 5);
    geometry.Spacing = glm::dvec3(0.5, 2.0, 3.0);
    geometry.Direction = glm::dmat3(glm::dvec3(0, 1, 0), glm::dvec3(0, 0, -1), glm::dvec3(1, 0, 0));
    return geometry;
}

// 축 배정과 크기 : 축상 CT에서 관상은 (i, k), 시상은 (j, k)를 화면에 놓음
TEST(SlicePlaneTest, AxialAcquisitionUsesExpectedVoxelAxes)
{
    const VolumeGeometry geometry = MakePancreasLikeGeometry();

    const SlicePlane axial = MakeSlicePlane(geometry, SliceAxis::AXIAL);
    EXPECT_EQ(glm::ivec3(axial.ColumnAxis, axial.RowAxis, axial.NormalAxis), glm::ivec3(0, 1, 2));
    EXPECT_EQ(axial.SliceCount, 5);

    const SlicePlane coronal = MakeSlicePlane(geometry, SliceAxis::CORONAL);
    EXPECT_EQ(glm::ivec3(coronal.ColumnAxis, coronal.RowAxis, coronal.NormalAxis), glm::ivec3(0, 2, 1));
    EXPECT_EQ(coronal.PixelCount, glm::ivec2(8, 5));
    EXPECT_EQ(coronal.SliceCount, 6);
    EXPECT_DOUBLE_EQ(GetPlaneSize(coronal).x, 4.0);
    EXPECT_DOUBLE_EQ(GetPlaneSize(coronal).y, 15.0);

    const SlicePlane sagittal = MakeSlicePlane(geometry, SliceAxis::SAGITTAL);
    EXPECT_EQ(glm::ivec3(sagittal.ColumnAxis, sagittal.RowAxis, sagittal.NormalAxis), glm::ivec3(1, 2, 0));
    EXPECT_EQ(sagittal.SliceCount, 8);
}

// 표준 방향 : 어떤 방향으로 찍은 시리즈든 축상 R/A, 관상 R/S, 시상 A/S가 왼쪽/위
TEST(SlicePlaneTest, ScreenFollowsRadiologicalConventionForAnyAcquisition)
{
    for (const VolumeGeometry& geometry : { MakePancreasLikeGeometry(), MakeSagittalAcquisition() })
    {
        const auto labels = [&geometry](SliceAxis axis)
        {
            const SlicePlane plane = MakeSlicePlane(geometry, axis);
            return MakeOrientationLabels(plane.ScreenRight, plane.ScreenDown);
        };
        EXPECT_EQ(labels(SliceAxis::AXIAL).Left, "R");
        EXPECT_EQ(labels(SliceAxis::AXIAL).Top, "A");
        EXPECT_EQ(labels(SliceAxis::CORONAL).Left, "R");
        EXPECT_EQ(labels(SliceAxis::CORONAL).Top, "S");
        EXPECT_EQ(labels(SliceAxis::SAGITTAL).Left, "A");
        EXPECT_EQ(labels(SliceAxis::SAGITTAL).Top, "S");
    }
}

// 화면 방향과 좌표 변환의 일치 : 화면에서 오른쪽/아래로 1 mm 가면 환자 좌표도 ScreenRight/ScreenDown으로 1 mm 감
TEST(SlicePlaneTest, PlaneMovementMatchesPatientDirection)
{
    for (const VolumeGeometry& geometry : { MakePancreasLikeGeometry(), MakeSagittalAcquisition() })
    {
        for (const SliceAxis axis : SLICE_AXES)
        {
            const SlicePlane plane = MakeSlicePlane(geometry, axis);
            const auto patientAt = [&](double x, double y)
            { return IndexToPatient(geometry, PlaneToVoxel(plane, glm::dvec2(x, y), 1)); };
            const glm::dvec3 right = patientAt(2.0, 1.0) - patientAt(1.0, 1.0);
            const glm::dvec3 down = patientAt(1.0, 2.0) - patientAt(1.0, 1.0);
            EXPECT_NEAR(glm::distance(right, plane.ScreenRight), 0.0, 1e-9);
            EXPECT_NEAR(glm::distance(down, plane.ScreenDown), 0.0, 1e-9);
        }
    }
}

// 왕복 변환 : 평면 -> 복셀 -> 평면이 제자리로 돌아오고, 정수 번호는 실수 위치를 반올림한 것과 같음
TEST(SlicePlaneTest, PlaneVoxelRoundTrip)
{
    const VolumeGeometry geometry = MakePancreasLikeGeometry();
    for (const SliceAxis axis : SLICE_AXES)
    {
        const SlicePlane plane = MakeSlicePlane(geometry, axis);
        const glm::dvec2 position(1.3, 4.1);
        const glm::dvec3 voxel = PlaneToVoxel(plane, position, 2);
        EXPECT_NEAR(glm::distance(VoxelToPlane(plane, voxel), position), 0.0, 1e-9);
        EXPECT_EQ(PlaneToVoxelIndex(plane, position, 2), glm::ivec3(glm::round(voxel)));
        EXPECT_EQ(PlaneToVoxelIndex(plane, position, 2)[plane.NormalAxis], 2);
    }
}

// 셰이더 좌표와 CPU 좌표의 일치 : 화면의 같은 점에서 GPU가 읽는 텍스처 좌표와 CPU의 복셀 위치가 같은 곳
TEST(SlicePlaneTest, TextureFrameMatchesVoxelPosition)
{
    for (const VolumeGeometry& geometry : { MakePancreasLikeGeometry(), MakeSagittalAcquisition() })
    {
        for (const SliceAxis axis : SLICE_AXES)
        {
            const SlicePlane plane = MakeSlicePlane(geometry, axis);
            const SliceTextureFrame frame = MakeSliceTextureFrame(plane, 3);
            const glm::dvec2 uv(0.2, 0.7);
            const glm::dvec3 texture = glm::dvec3(frame.Origin) + uv.x * glm::dvec3(frame.Right) + uv.y * glm::dvec3(frame.Down);
            const glm::dvec3 voxel = PlaneToVoxel(plane, uv * GetPlaneSize(plane), 3);
            const glm::dvec3 expected = (voxel + 0.5) / glm::dvec3(geometry.Dimensions);
            EXPECT_NEAR(glm::distance(texture, expected), 0.0, 1e-6);
        }
    }
}
