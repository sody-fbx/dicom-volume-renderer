#include "medical/volume_geometry.h"

#include <gtest/gtest.h>

#include <glm/gtc/matrix_transform.hpp>

#include <vector>

// 벡터 비교 도우미 : 성분별로 오차 안에서 같은지
static void ExpectNear(const glm::dvec3& actual, const glm::dvec3& expected, double tolerance = 1e-9)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

// 표준 축상 CT 기하 : 512 * 512 * 100, 0.7 mm 픽셀, 2.5 mm 슬라이스, 단위 방향
static VolumeGeometry MakeAxialGeometry()
{
    VolumeGeometry geometry;
    geometry.Dimensions = glm::ivec3(512, 512, 100);
    geometry.Spacing = glm::dvec3(0.7, 0.7, 2.5);
    geometry.Origin = glm::dvec3(-179.0, -200.0, -300.0);
    geometry.Direction = glm::dmat3(1.0);
    return geometry;
}

// 인덱스 -> 환자 좌표 : 원점은 Origin, 한 칸은 Spacing만큼
TEST(VolumeGeometryTest, IndexToPatientUsesSpacingAndOrigin)
{
    const VolumeGeometry geometry = MakeAxialGeometry();
    ExpectNear(IndexToPatient(geometry, glm::dvec3(0.0)), geometry.Origin);
    ExpectNear(IndexToPatient(geometry, glm::dvec3(10.0, 20.0, 4.0)), glm::dvec3(-172.0, -186.0, -290.0));
}

// 방향 행렬 반영 : z축 기준 90도 돈 격자라면 i가 늘 때 환자 +y로 감
TEST(VolumeGeometryTest, IndexToPatientUsesDirection)
{
    VolumeGeometry geometry = MakeAxialGeometry();
    geometry.Direction = glm::dmat3(glm::rotate(glm::dmat4(1.0), glm::radians(90.0), glm::dvec3(0.0, 0.0, 1.0)));
    ExpectNear(IndexToPatient(geometry, glm::dvec3(1.0, 0.0, 0.0)) - geometry.Origin, glm::dvec3(0.0, 0.7, 0.0));
}

// 역변환 : 인덱스 -> 환자 -> 인덱스가 제자리로 돌아옴
TEST(VolumeGeometryTest, PatientToIndexRoundTrip)
{
    VolumeGeometry geometry = MakeAxialGeometry();
    geometry.Direction = glm::dmat3(glm::rotate(glm::dmat4(1.0), glm::radians(15.0), glm::dvec3(1.0, 0.0, 0.0)));
    const glm::dvec3 index(123.25, 45.5, 67.0);
    ExpectNear(PatientToIndex(geometry, IndexToPatient(geometry, index)), index, 1e-9);
}

// 방향 글자 : 축 방향 하나면 한 글자, 비스듬하면 큰 성분부터 두 글자
TEST(VolumeGeometryTest, OrientationLetters)
{
    EXPECT_EQ(OrientationLetters(glm::dvec3(1.0, 0.0, 0.0)), "L");
    EXPECT_EQ(OrientationLetters(glm::dvec3(-1.0, 0.0, 0.0)), "R");
    EXPECT_EQ(OrientationLetters(glm::dvec3(0.0, 1.0, 0.0)), "P");
    EXPECT_EQ(OrientationLetters(glm::dvec3(0.0, -1.0, 0.0)), "A");
    EXPECT_EQ(OrientationLetters(glm::dvec3(0.0, 0.0, 1.0)), "S");
    EXPECT_EQ(OrientationLetters(glm::dvec3(0.0, 0.0, -1.0)), "I");
    EXPECT_EQ(OrientationLetters(glm::normalize(glm::dvec3(0.8, 0.6, 0.0))), "LP");
    // 작은 기울기(약 3도)는 글자에 넣지 않음
    EXPECT_EQ(OrientationLetters(glm::normalize(glm::dvec3(1.0, 0.05, 0.0))), "L");
}

// 표준 축상 화면 : 화면 오른쪽 = 환자 왼쪽(L), 위 = 앞(A) (영상의학 표준 표시)
TEST(VolumeGeometryTest, AxialScreenLabelsFollowRadiologicalConvention)
{
    const OrientationLabels labels = MakeOrientationLabels(glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(0.0, 1.0, 0.0));
    EXPECT_EQ(labels.Right, "L");
    EXPECT_EQ(labels.Left, "R");
    EXPECT_EQ(labels.Top, "A");
    EXPECT_EQ(labels.Bottom, "P");
}

// 표준 방향 맞춤 : 저장 방향이 달라도 축상은 왼쪽 R/위 A, 관상은 왼쪽 R/위 S, 시상은 왼쪽 A/위 S로 보임
TEST(VolumeGeometryTest, StandardSliceFlipGivesRadiologicalConvention)
{
    struct FlipCase
    {
        glm::dvec3 ColumnStep;
        glm::dvec3 RowStep;
        bool Horizontal;
        bool Vertical;
        const char* Left;
        const char* Top;
    };
    const std::vector<FlipCase> cases{
        // 축상 : 표준 저장, 행 뒤집힘(Pancreas-CT), 열 뒤집힘, 둘 다(엎드린 자세로 저장된 시리즈)
        { { 1, 0, 0 }, { 0, 1, 0 }, false, false, "R", "A" },
        { { 1, 0, 0 }, { 0, -1, 0 }, false, true, "R", "A" },
        { { -1, 0, 0 }, { 0, 1, 0 }, true, false, "R", "A" },
        { { -1, 0, 0 }, { 0, -1, 0 }, true, true, "R", "A" },
        // 관상과 시상 : 행이 발에서 머리로 저장된 경우
        { { 1, 0, 0 }, { 0, 0, 1 }, false, true, "R", "S" },
        { { 0, 1, 0 }, { 0, 0, 1 }, false, true, "A", "S" },
    };
    for (const FlipCase& c : cases)
    {
        const SliceFlip flip = StandardSliceFlip(c.ColumnStep, c.RowStep);
        EXPECT_EQ(flip.Horizontal, c.Horizontal);
        EXPECT_EQ(flip.Vertical, c.Vertical);
        const OrientationLabels labels = MakeOrientationLabels(flip.Horizontal ? -c.ColumnStep : c.ColumnStep,
                                                               flip.Vertical ? -c.RowStep : c.RowStep);
        EXPECT_EQ(labels.Left, c.Left);
        EXPECT_EQ(labels.Top, c.Top);
    }
}

// 평면 -> 픽셀 번호 : 뒤집은 축은 반대쪽 끝에서 세고, 단면 밖은 범위 밖 번호가 됨
TEST(VolumeGeometryTest, PlaneToPixelUndoesFlip)
{
    VolumeGeometry geometry;
    geometry.Dimensions = glm::ivec3(8, 6, 5);
    geometry.Spacing = glm::dvec3(0.5, 2.0, 1.0);
    const glm::ivec2 count(geometry.Dimensions);
    const glm::dvec2 spacing(geometry.Spacing);
    const glm::dvec2 plane(1.1, 3.0);
    EXPECT_EQ(PlaneToPixel(count, spacing, plane, SliceFlip{}), glm::ivec2(2, 1));
    EXPECT_EQ(PlaneToPixel(count, spacing, plane, SliceFlip{ false, true }), glm::ivec2(2, 4));
    EXPECT_EQ(PlaneToPixel(count, spacing, plane, SliceFlip{ true, false }), glm::ivec2(5, 1));

    const SliceFlip both{ true, true };
    EXPECT_FALSE(IsInsideVolume(geometry.Dimensions, glm::ivec3(PlaneToPixel(count, spacing, { -0.1, 3.0 }, both), 0)));
    EXPECT_FALSE(IsInsideVolume(geometry.Dimensions, glm::ivec3(PlaneToPixel(count, spacing, { 1.1, 12.1 }, both), 0)));
}

// 간격 분석 : 고른 간격, 오름차순
TEST(VolumeGeometryTest, SliceSpacingUniformAscending)
{
    const std::vector<glm::dvec3> positions{ { 0, 0, -10.0 }, { 0, 0, -7.5 }, { 0, 0, -5.0 }, { 0, 0, -2.5 } };
    const SliceSpacingInfo info = AnalyzeSliceSpacing(positions, glm::dvec3(0.0, 0.0, 1.0));
    EXPECT_TRUE(info.Ascending);
    EXPECT_TRUE(info.Uniform);
    EXPECT_NEAR(info.MeanSpacing, 2.5, 1e-12);
}

// 간격 분석 : 내림차순이면 Ascending = false (간격 자체는 양수)
TEST(VolumeGeometryTest, SliceSpacingDetectsDescendingOrder)
{
    const std::vector<glm::dvec3> positions{ { 0, 0, 5.0 }, { 0, 0, 4.0 }, { 0, 0, 3.0 } };
    const SliceSpacingInfo info = AnalyzeSliceSpacing(positions, glm::dvec3(0.0, 0.0, 1.0));
    EXPECT_FALSE(info.Ascending);
    EXPECT_NEAR(info.MeanSpacing, 1.0, 1e-12);
}

// 간격 분석 : 슬라이스 하나가 빠지면 Uniform = false
TEST(VolumeGeometryTest, SliceSpacingDetectsMissingSlice)
{
    const std::vector<glm::dvec3> positions{ { 0, 0, 0.0 }, { 0, 0, 1.0 }, { 0, 0, 3.0 }, { 0, 0, 4.0 } };
    const SliceSpacingInfo info = AnalyzeSliceSpacing(positions, glm::dvec3(0.0, 0.0, 1.0));
    EXPECT_FALSE(info.Uniform);
    EXPECT_NEAR(info.MinSpacing, 1.0, 1e-12);
    EXPECT_NEAR(info.MaxSpacing, 2.0, 1e-12);
}

// 복셀 접근 : 1차원 위치와 범위 검사
TEST(VolumeGeometryTest, VoxelOffsetAndBounds)
{
    const glm::ivec3 dimensions(4, 3, 2);
    EXPECT_EQ(VoxelOffset(dimensions, glm::ivec3(0, 0, 0)), 0u);
    EXPECT_EQ(VoxelOffset(dimensions, glm::ivec3(3, 0, 0)), 3u);
    EXPECT_EQ(VoxelOffset(dimensions, glm::ivec3(0, 1, 0)), 4u);
    EXPECT_EQ(VoxelOffset(dimensions, glm::ivec3(0, 0, 1)), 12u);
    EXPECT_TRUE(IsInsideVolume(dimensions, glm::ivec3(3, 2, 1)));
    EXPECT_FALSE(IsInsideVolume(dimensions, glm::ivec3(4, 0, 0)));
    EXPECT_FALSE(IsInsideVolume(dimensions, glm::ivec3(0, -1, 0)));
}
