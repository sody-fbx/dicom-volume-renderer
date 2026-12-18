#pragma once

#include "medical/dicom_volume.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

// 복셀 인덱스 -> 환자 좌표 : (i, j, k) 복셀 중심의 LPS 좌표 mm
[[nodiscard]] glm::dvec3 IndexToPatient(const VolumeGeometry& geometry, const glm::dvec3& index);

// 환자 좌표 -> 복셀 인덱스 : IndexToPatient의 역변환 (결과는 실수 인덱스. 반올림은 호출하는 쪽이 정함)
[[nodiscard]] glm::dvec3 PatientToIndex(const VolumeGeometry& geometry, const glm::dvec3& patient);

// 방향 글자 : LPS 방향 벡터를 화면 가장자리 글자로 바꿈 (예: (1, 0, 0) -> "L", 비스듬하면 "LP"처럼 큰 성분 순서로 최대 3글자)
[[nodiscard]] std::string OrientationLetters(const glm::dvec3& direction);

// 화면 방향 글자 네 개 : 화면 오른쪽, 아래쪽이 가리키는 LPS 방향으로 상하좌우 가장자리 글자를 만듬
struct OrientationLabels
{
    std::string Left;
    std::string Right;
    std::string Top;
    std::string Bottom;
};
[[nodiscard]] OrientationLabels MakeOrientationLabels(const glm::dvec3& screenRight, const glm::dvec3& screenDown);

// 단면 뒤집기 : 저장된 행/열 순서를 화면에 그릴 때 좌우/상하로 뒤집을지
struct SliceFlip
{
    bool Horizontal = false;     // 열 번호 i가 큰 쪽을 화면 왼쪽에 둠
    bool Vertical = false;       // 행 번호 j가 큰 쪽을 화면 위쪽에 둠
};

// 표준 방향 맞춤 : 단면의 i, j 방향(LPS)을 보고 영상의학 표준 표시가 되도록 뒤집을 축을 정함 (축상 단면이면 왼쪽 R, 위 A)
[[nodiscard]] SliceFlip StandardSliceFlip(const glm::dvec3& columnStep, const glm::dvec3& rowStep);

// 단면 평면 좌표 -> 픽셀 번호 : 화면에 놓인 단면의 왼쪽 위 모서리에서 잰 위치(mm)를 저장된 가로/세로 번호로 바꿈 (범위 검사는 하지 않음)
[[nodiscard]] glm::ivec2 PlaneToPixel(const glm::ivec2& pixelCount, const glm::dvec2& pixelSpacing, const glm::dvec2& plane,
                                     const SliceFlip& flip);

// 슬라이스 간격 분석 결과 : 위치가 정렬돼 있는지, 간격이 고른지
struct SliceSpacingInfo
{
    double MeanSpacing = 0.0;    // 평균 간격 mm (부호 없음)
    double MinSpacing = 0.0;     // 가장 좁은 간격 mm
    double MaxSpacing = 0.0;     // 가장 넓은 간격 mm
    bool Ascending = true;       // 모든 슬라이스가 normal 방향으로 증가하는 순서이면 true
    bool Uniform = true;         // 최대/최소 간격 차이가 허용 오차 안이면 true (빠진 슬라이스가 없음)
};

// 슬라이스 간격 분석 : 슬라이스 위치(Image Position Patient)들을 normal 방향으로 투영해 순서와 간격을 검사
[[nodiscard]] SliceSpacingInfo AnalyzeSliceSpacing(const std::vector<glm::dvec3>& positions, const glm::dvec3& normal);
