#include "medical/dicom_tags.h"

#include <charconv>
#include <cstddef>
#include <system_error>

std::string_view TrimDicomString(std::string_view text)
{
    // 공백 문자 : 스페이스, 탭, 줄바꿈, NUL(일부 장비가 패딩에 씀)
    constexpr std::string_view WHITESPACE(" \t\r\n\0", 5);
    const std::size_t first = text.find_first_not_of(WHITESPACE);
    if (first == std::string_view::npos)
        return {};
    const std::size_t last = text.find_last_not_of(WHITESPACE);
    return text.substr(first, last - first + 1);
}

std::optional<std::vector<double>> ParseDicomDecimals(std::string_view text)
{
    std::vector<double> values;
    std::string_view rest = text;
    while (true)
    {
        // 값 하나 자르기 : 다음 '\' 앞까지
        const std::size_t separator = rest.find('\\');
        const std::string_view token = TrimDicomString(rest.substr(0, separator));
        if (token.empty())
            return std::nullopt;

        // 숫자 변환 : 문자열 전체가 숫자여야 성공
        std::string_view number = token;
        if (number.front() == '+')
            number.remove_prefix(1);
        double value = 0.0;
        const auto [ptr, ec] = std::from_chars(number.data(), number.data() + number.size(), value);
        if (ec != std::errc() || ptr != number.data() + number.size())
            return std::nullopt;
        values.push_back(value);

        if (separator == std::string_view::npos)
            break;
        rest.remove_prefix(separator + 1);
    }
    return values;
}

std::optional<double> ParseDicomDecimal(std::string_view text)
{
    const std::optional<std::vector<double>> values = ParseDicomDecimals(text);
    if (!values || values->empty())
        return std::nullopt;
    return values->front();
}

std::optional<glm::dvec3> ParseDicomVector3(std::string_view text)
{
    const std::optional<std::vector<double>> values = ParseDicomDecimals(text);
    if (!values || values->size() != 3)
        return std::nullopt;
    return glm::dvec3((*values)[0], (*values)[1], (*values)[2]);
}
