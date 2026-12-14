#include "medical/dicom_tags.h"

#include <gtest/gtest.h>

#include <string>

// 값 하나 : 공백 패딩과 부호
TEST(DicomTagsTest, ParsesSingleDecimal)
{
    EXPECT_DOUBLE_EQ(ParseDicomDecimal("-1024").value(), -1024.0);
    EXPECT_DOUBLE_EQ(ParseDicomDecimal(" 1 ").value(), 1.0);
    EXPECT_DOUBLE_EQ(ParseDicomDecimal("+0.5").value(), 0.5);
    EXPECT_DOUBLE_EQ(ParseDicomDecimal("1e2").value(), 100.0);
}

// 여러 값 : '\'로 구분, ParseDicomDecimal은 첫 값만
TEST(DicomTagsTest, ParsesMultiValue)
{
    EXPECT_DOUBLE_EQ(ParseDicomDecimal("40\\400").value(), 40.0);
    const auto values = ParseDicomDecimals("0.703125\\0.703125 ");
    ASSERT_TRUE(values.has_value());
    ASSERT_EQ(values->size(), 2u);
    EXPECT_DOUBLE_EQ((*values)[1], 0.703125);
}

// 3차원 벡터 : 값이 정확히 3개일 때만
TEST(DicomTagsTest, ParsesVector3)
{
    const auto position = ParseDicomVector3("-175.5\\-180.0\\-245.25");
    ASSERT_TRUE(position.has_value());
    EXPECT_DOUBLE_EQ(position->x, -175.5);
    EXPECT_DOUBLE_EQ(position->y, -180.0);
    EXPECT_DOUBLE_EQ(position->z, -245.25);
    EXPECT_FALSE(ParseDicomVector3("1\\2").has_value());
    EXPECT_FALSE(ParseDicomVector3("1\\2\\3\\4").has_value());
}

// 잘못된 값 : 빈 문자열, 숫자가 아닌 글자, 빈 칸이 낀 다중 값
TEST(DicomTagsTest, RejectsInvalidText)
{
    EXPECT_FALSE(ParseDicomDecimal("").has_value());
    EXPECT_FALSE(ParseDicomDecimal("   ").has_value());
    EXPECT_FALSE(ParseDicomDecimal("abc").has_value());
    EXPECT_FALSE(ParseDicomDecimal("12abc").has_value());
    EXPECT_FALSE(ParseDicomDecimals("1\\\\2").has_value());
}

// 문자열 정리 : 끝의 공백과 NUL 패딩 제거
TEST(DicomTagsTest, TrimsPadding)
{
    EXPECT_EQ(TrimDicomString(" CT "), "CT");
    const std::string withNul("CT\0", 3);
    EXPECT_EQ(TrimDicomString(withNul), "CT");
}
