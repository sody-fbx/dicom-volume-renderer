#pragma once

#include <glm/glm.hpp>

#include <optional>
#include <string_view>
#include <vector>

// DICOM 숫자 문자열 파싱 : "DS(Decimal String)" 값을 숫자 배열로 바꿈 (예: "-1024", "40\\400", " 0.703125\\0.703125 ")
// 하나라도 숫자로 읽지 못하면 std::nullopt
[[nodiscard]] std::optional<std::vector<double>> ParseDicomDecimals(std::string_view text);

// 첫 번째 값만 : Window Center처럼 값이 여러 개일 수 있지만 첫 값만 쓰는 태그용
[[nodiscard]] std::optional<double> ParseDicomDecimal(std::string_view text);

// 3차원 벡터 : Image Position Patient(0020,0032)처럼 값이 정확히 3개인 태그용
[[nodiscard]] std::optional<glm::dvec3> ParseDicomVector3(std::string_view text);

// 문자열 앞뒤 공백 제거 : DICOM 문자열 태그는 길이를 짝수로 맞추려고 끝에 공백을 붙임
[[nodiscard]] std::string_view TrimDicomString(std::string_view text);
