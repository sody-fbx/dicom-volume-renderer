#include "medical/volume_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

// 비스듬한 성분 기준 : 단위 방향 벡터의 성분이 이 값보다 작으면 방향 글자에서 뺌 (약 17도 이상 기울어야 글자가 붙음)
constexpr double OBLIQUE_THRESHOLD = 0.3;

// 간격 허용 오차 : 최대, 최소 간격 차이가 이 값(mm) 이하이면 고른 간격으로 봄
constexpr double SPACING_TOLERANCE_MM = 0.05;

glm::dvec3 IndexToPatient(const VolumeGeometry& geometry, const glm::dvec3& index)
{
    return geometry.Origin + geometry.Direction * (index * geometry.Spacing);
}

glm::dvec3 PatientToIndex(const VolumeGeometry& geometry, const glm::dvec3& patient)
{
    return (glm::inverse(geometry.Direction) * (patient - geometry.Origin)) / geometry.Spacing;
}

std::string OrientationLetters(const glm::dvec3& direction)
{
    // 축별 글자 : [축][0] = 양의 방향, [축][1] = 음의 방향
    constexpr std::array<std::array<char, 2>, 3> LETTERS{ { { 'L', 'R' }, { 'P', 'A' }, { 'S', 'I' } } };

    // 큰 성분 순서 : 절댓값이 큰 축부터 글자를 붙임
    std::array<int, 3> axes{ 0, 1, 2 };
    std::sort(axes.begin(), axes.end(),
              [&direction](int a, int b) { return std::abs(direction[a]) > std::abs(direction[b]); });

    std::string letters;
    for (const int axis : axes)
    {
        const double component = direction[axis];
        if (std::abs(component) < OBLIQUE_THRESHOLD)
            continue;
        letters += LETTERS[static_cast<std::size_t>(axis)][component > 0.0 ? 0 : 1];
    }
    return letters;
}

OrientationLabels MakeOrientationLabels(const glm::dvec3& screenRight, const glm::dvec3& screenDown)
{
    // 가장자리 글자 : 오른쪽/아래쪽은 그 방향, 왼쪽/위쪽은 반대 방향의 글자
    OrientationLabels labels;
    labels.Right = OrientationLetters(screenRight);
    labels.Left = OrientationLetters(-screenRight);
    labels.Bottom = OrientationLetters(screenDown);
    labels.Top = OrientationLetters(-screenDown);
    return labels;
}

// 주축 : 절댓값이 가장 큰 성분의 번호 (0 = x, 1 = y, 2 = z)
static int DominantAxis(const glm::dvec3& direction)
{
    const glm::dvec3 size = glm::abs(direction);
    if (size.x >= size.y && size.x >= size.z)
        return 0;
    return size.y >= size.z ? 1 : 2;
}

SliceFlip StandardSliceFlip(const glm::dvec3& columnStep, const glm::dvec3& rowStep)
{
    // 원하는 부호 : 화면 오른쪽은 L(+x) 또는 P(+y), 화면 아래는 P(+y) 또는 I(-z)
    constexpr std::array<double, 3> RIGHT_SIGN{ 1.0, 1.0, 1.0 };
    constexpr std::array<double, 3> DOWN_SIGN{ 1.0, 1.0, -1.0 };

    const int rightAxis = DominantAxis(columnStep);
    const int downAxis = DominantAxis(rowStep);
    SliceFlip flip;
    flip.Horizontal = columnStep[rightAxis] * RIGHT_SIGN[static_cast<std::size_t>(rightAxis)] < 0.0;
    flip.Vertical = rowStep[downAxis] * DOWN_SIGN[static_cast<std::size_t>(downAxis)] < 0.0;
    return flip;
}

glm::ivec2 PlaneToPixel(const glm::ivec2& pixelCount, const glm::dvec2& pixelSpacing, const glm::dvec2& plane,
                        const SliceFlip& flip)
{
    // 칸 번호 : 화면 왼쪽 위 모서리에서 센 칸. 간격으로 나누고 내림
    glm::ivec2 pixel(static_cast<int>(std::floor(plane.x / pixelSpacing.x)),
                     static_cast<int>(std::floor(plane.y / pixelSpacing.y)));

    // 뒤집기 되돌리기 : 뒤집어 그린 축은 반대쪽 끝에서 센 번호가 저장된 번호
    if (flip.Horizontal)
        pixel.x = pixelCount.x - 1 - pixel.x;
    if (flip.Vertical)
        pixel.y = pixelCount.y - 1 - pixel.y;
    return pixel;
}

SliceSpacingInfo AnalyzeSliceSpacing(const std::vector<glm::dvec3>& positions, const glm::dvec3& normal)
{
    SliceSpacingInfo info;
    if (positions.size() < 2)
        return info;

    // 이웃 간격 : 위치를 normal 방향 한 숫자로 투영한 뒤 차이를 구함
    const glm::dvec3 unitNormal = glm::normalize(normal);
    double sum = 0.0;
    info.MinSpacing = std::numeric_limits<double>::max();
    info.MaxSpacing = 0.0;
    for (std::size_t i = 1; i < positions.size(); ++i)
    {
        const double step = glm::dot(positions[i] - positions[i - 1], unitNormal);
        if (step <= 0.0)
            info.Ascending = false;
        const double spacing = std::abs(step);
        sum += spacing;
        info.MinSpacing = std::min(info.MinSpacing, spacing);
        info.MaxSpacing = std::max(info.MaxSpacing, spacing);
    }
    info.MeanSpacing = sum / static_cast<double>(positions.size() - 1);
    info.Uniform = (info.MaxSpacing - info.MinSpacing) <= SPACING_TOLERANCE_MM;
    return info;
}
