#include "dicom_test_series.h"

#include "medical/dicom_loader.h"
#include "medical/volume_geometry.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

// 임시 폴더 픽스처 : 테스트마다 빈 임시 폴더를 만들고, 끝나면 지움
class DicomLoaderTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();
        directory = std::filesystem::temp_directory_path() / ("dvr_tests_" + testName + "_" + std::to_string(stamp));
        std::filesystem::create_directories(directory);
    }

    void TearDown() override
    {
        std::error_code error;
        std::filesystem::remove_all(directory, error);
    }

    std::filesystem::path directory;
};

// 시리즈 찾기 : 파일 5개가 시리즈 하나로 묶임
TEST_F(DicomLoaderTest, FindsSyntheticSeries)
{
    const SyntheticSeriesSpec spec;
    ASSERT_TRUE(WriteSyntheticSeries(directory, spec));

    const std::vector<DicomSeriesInfo> seriesList = FindDicomSeries(directory);
    ASSERT_EQ(seriesList.size(), 1u);
    EXPECT_EQ(seriesList[0].FileNames.size(), static_cast<std::size_t>(spec.Slices));
    EXPECT_EQ(seriesList[0].Modality, "CT");
    EXPECT_EQ(seriesList[0].SeriesDescription, "Synthetic test series");
}

// 시리즈 읽기 : 크기, 간격, 원점, 방향, 태그, 진행률
TEST_F(DicomLoaderTest, LoadsGeometryAndTags)
{
    const SyntheticSeriesSpec spec;
    ASSERT_TRUE(WriteSyntheticSeries(directory, spec));
    const std::vector<DicomSeriesInfo> seriesList = FindDicomSeries(directory);
    ASSERT_EQ(seriesList.size(), 1u);

    std::atomic<float> progress{ 0.0f };
    const std::optional<DicomVolume> volume = LoadDicomSeries(seriesList[0], &progress);
    ASSERT_TRUE(volume.has_value());
    EXPECT_FLOAT_EQ(progress.load(), 1.0f);

    const VolumeGeometry& geometry = volume->Geometry;
    EXPECT_EQ(geometry.Dimensions, glm::ivec3(spec.Columns, spec.Rows, spec.Slices));
    EXPECT_NEAR(geometry.Spacing.x, spec.Spacing.x, 1e-4);
    EXPECT_NEAR(geometry.Spacing.y, spec.Spacing.y, 1e-4);
    EXPECT_NEAR(geometry.Spacing.z, spec.Spacing.z, 1e-4);
    EXPECT_NEAR(geometry.Origin.x, spec.Origin.x, 1e-4);
    EXPECT_NEAR(geometry.Origin.y, spec.Origin.y, 1e-4);
    EXPECT_NEAR(geometry.Origin.z, spec.Origin.z, 1e-4);
    EXPECT_NEAR(geometry.Direction[2].z, 1.0, 1e-6);

    EXPECT_EQ(volume->Modality, "CT");
    EXPECT_DOUBLE_EQ(volume->RescaleSlope, 1.0);
    EXPECT_DOUBLE_EQ(volume->RescaleIntercept, spec.RescaleIntercept);
    ASSERT_TRUE(volume->DefaultWindow.has_value());
    EXPECT_FLOAT_EQ(volume->DefaultWindow->Center, 40.0f);
    EXPECT_FLOAT_EQ(volume->DefaultWindow->Width, 400.0f);
}

// HU와 슬라이스 순서 : 파일 이름이 위치와 반대 순서여도 k = 0이 가장 낮은 위치이고, 모든 복셀 HU가 정답과 같음
TEST_F(DicomLoaderTest, LoadsHUInPositionOrder)
{
    const SyntheticSeriesSpec spec;
    ASSERT_TRUE(WriteSyntheticSeries(directory, spec));
    const std::vector<DicomSeriesInfo> seriesList = FindDicomSeries(directory);
    ASSERT_EQ(seriesList.size(), 1u);

    const std::optional<DicomVolume> volume = LoadDicomSeries(seriesList[0]);
    ASSERT_TRUE(volume.has_value());
    for (int k = 0; k < spec.Slices; ++k)
        for (int j = 0; j < spec.Rows; ++j)
            for (int i = 0; i < spec.Columns; ++i)
                ASSERT_EQ(GetVoxel(*volume, glm::ivec3(i, j, k)).value(), SyntheticHU(i, j, k))
                    << "at (" << i << ", " << j << ", " << k << ")";

    // 마지막 슬라이스 위치 : 원점 + (슬라이스 수 - 1) * 간격
    const glm::dvec3 last = IndexToPatient(volume->Geometry, glm::dvec3(0.0, 0.0, spec.Slices - 1));
    EXPECT_NEAR(last.z, spec.Origin.z + (spec.Slices - 1) * spec.Spacing.z, 1e-4);
}

// 실패 처리 : 없는 폴더는 빈 목록, 빈 시리즈는 std::nullopt (예외가 밖으로 나오지 않음)
TEST_F(DicomLoaderTest, FailsGracefully)
{
    EXPECT_TRUE(FindDicomSeries(directory / "does_not_exist").empty());
    EXPECT_TRUE(FindDicomSeries(directory).empty());
    EXPECT_FALSE(LoadDicomSeries(DicomSeriesInfo{}).has_value());
}
