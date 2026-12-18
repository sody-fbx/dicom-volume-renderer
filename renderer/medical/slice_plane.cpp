#include "medical/slice_plane.h"

#include <algorithm>
#include <cmath>

// 환자 축 -> 복셀 축 짝짓기 : 결과[0] = 좌우(x)에 가장 가까운 복셀 축, [1] = 앞뒤(y), [2] = 위아래(z)
static std::array<int, 3> MatchVoxelAxes(const glm::dmat3& direction)
{
    std::array<int, 3> candidate{ 0, 1, 2 };
    std::array<int, 3> best = candidate;
    double bestScore = -1.0;
    do
    {
        // 일치도 : 복셀 축 방향 벡터의 해당 환자 축 성분 크기 (1이면 나란함, 0이면 수직)
        const double score = std::abs(direction[candidate[0]].x) + std::abs(direction[candidate[1]].y) +
                             std::abs(direction[candidate[2]].z);
        if (score > bestScore)
        {
            bestScore = score;
            best = candidate;
        }
    } while (std::next_permutation(candidate.begin(), candidate.end()));
    return best;
}

SlicePlane MakeSlicePlane(const VolumeGeometry& geometry, SliceAxis axis)
{
    // 화면 축 배정 : 가로/세로/넘기는 방향에 놓을 환자 축을 고르고 복셀 축으로 바꿈
    const auto [leftRight, frontBack, upDown] = MatchVoxelAxes(geometry.Direction);
    SlicePlane plane;
    plane.Axis = axis;
    switch (axis)
    {
    case SliceAxis::AXIAL:
        plane.ColumnAxis = leftRight;
        plane.RowAxis = frontBack;
        plane.NormalAxis = upDown;
        break;
    case SliceAxis::CORONAL:
        plane.ColumnAxis = leftRight;
        plane.RowAxis = upDown;
        plane.NormalAxis = frontBack;
        break;
    case SliceAxis::SAGITTAL:
        plane.ColumnAxis = frontBack;
        plane.RowAxis = upDown;
        plane.NormalAxis = leftRight;
        break;
    }

    // 뒤집기와 화면 방향 : 표준 표시(축상 왼쪽 R/위 A, 관상 왼쪽 R/위 S, 시상 왼쪽 A/위 S)에 맞춤
    const glm::dvec3 columnStep = geometry.Direction[plane.ColumnAxis];
    const glm::dvec3 rowStep = geometry.Direction[plane.RowAxis];
    plane.Flip = StandardSliceFlip(columnStep, rowStep);
    plane.ScreenRight = plane.Flip.Horizontal ? -columnStep : columnStep;
    plane.ScreenDown = plane.Flip.Vertical ? -rowStep : rowStep;

    // 크기와 간격 : 고른 복셀 축의 값을 그대로 가져옴
    plane.PixelCount = glm::ivec2(geometry.Dimensions[plane.ColumnAxis], geometry.Dimensions[plane.RowAxis]);
    plane.PixelSpacing = glm::dvec2(geometry.Spacing[plane.ColumnAxis], geometry.Spacing[plane.RowAxis]);
    plane.SliceCount = geometry.Dimensions[plane.NormalAxis];
    return plane;
}

glm::dvec2 GetPlaneSize(const SlicePlane& plane)
{
    return glm::dvec2(plane.PixelCount) * plane.PixelSpacing;
}

glm::dvec3 PlaneToVoxel(const SlicePlane& plane, const glm::dvec2& planeMm, int sliceIndex)
{
    // 칸 위치 : mm를 간격으로 나누고 0.5를 뺌
    glm::dvec2 pixel = planeMm / plane.PixelSpacing - 0.5;
    if (plane.Flip.Horizontal)
        pixel.x = plane.PixelCount.x - 1 - pixel.x;
    if (plane.Flip.Vertical)
        pixel.y = plane.PixelCount.y - 1 - pixel.y;

    glm::dvec3 voxel(0.0);
    voxel[plane.ColumnAxis] = pixel.x;
    voxel[plane.RowAxis] = pixel.y;
    voxel[plane.NormalAxis] = sliceIndex;
    return voxel;
}

glm::ivec3 PlaneToVoxelIndex(const SlicePlane& plane, const glm::dvec2& planeMm, int sliceIndex)
{
    const glm::ivec2 pixel = PlaneToPixel(plane.PixelCount, plane.PixelSpacing, planeMm, plane.Flip);
    glm::ivec3 index(0);
    index[plane.ColumnAxis] = pixel.x;
    index[plane.RowAxis] = pixel.y;
    index[plane.NormalAxis] = sliceIndex;
    return index;
}

glm::dvec2 VoxelToPlane(const SlicePlane& plane, const glm::dvec3& voxel)
{
    glm::dvec2 pixel(voxel[plane.ColumnAxis], voxel[plane.RowAxis]);
    if (plane.Flip.Horizontal)
        pixel.x = plane.PixelCount.x - 1 - pixel.x;
    if (plane.Flip.Vertical)
        pixel.y = plane.PixelCount.y - 1 - pixel.y;
    return (pixel + 0.5) * plane.PixelSpacing;
}

SliceTextureFrame MakeSliceTextureFrame(const SlicePlane& plane, int sliceIndex)
{
    // 가로/세로 벡터 : 텍스처의 한쪽 끝(0)에서 반대쪽 끝(1)까지. 뒤집은 축은 1에서 시작해 0으로 감
    SliceTextureFrame frame;
    frame.Origin = glm::vec3(0.0f);
    frame.Right = glm::vec3(0.0f);
    frame.Down = glm::vec3(0.0f);
    frame.Origin[plane.ColumnAxis] = plane.Flip.Horizontal ? 1.0f : 0.0f;
    frame.Right[plane.ColumnAxis] = plane.Flip.Horizontal ? -1.0f : 1.0f;
    frame.Origin[plane.RowAxis] = plane.Flip.Vertical ? 1.0f : 0.0f;
    frame.Down[plane.RowAxis] = plane.Flip.Vertical ? -1.0f : 1.0f;

    // 단면 위치 : sliceIndex번 복셀의 중심
    frame.Origin[plane.NormalAxis] =
        static_cast<float>((static_cast<double>(sliceIndex) + 0.5) / static_cast<double>(plane.SliceCount));
    return frame;
}
