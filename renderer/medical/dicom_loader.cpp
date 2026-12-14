#include "medical/dicom_loader.h"

#include "medical/dicom_tags.h"
#include "medical/volume_geometry.h"

// ITK 헤더 : DICOM 입출력(GDCM 백엔드), 시리즈 파일 목록, 시리즈 리더, 메타데이터 사전
#include <itkGDCMImageIO.h>
#include <itkGDCMSeriesFileNames.h>
#include <itkImage.h>
#include <itkImageSeriesReader.h>
#include <itkMetaDataObject.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <new>
#include <system_error>
#include <utility>

// CT 볼륨 타입 : 픽셀 int16(HU), 3차원
using CtPixelType = std::int16_t;
using CtImageType = itk::Image<CtPixelType, 3>;

// DICOM 태그 키 : ITK 메타데이터 사전은 "그룹|요소"를 소문자 16진수 문자열로 씀
constexpr const char* TAG_MODALITY = "0008|0060";
constexpr const char* TAG_SERIES_DESCRIPTION = "0008|103e";
constexpr const char* TAG_IMAGE_POSITION = "0020|0032";
constexpr const char* TAG_WINDOW_CENTER = "0028|1050";
constexpr const char* TAG_WINDOW_WIDTH = "0028|1051";
constexpr const char* TAG_RESCALE_INTERCEPT = "0028|1052";
constexpr const char* TAG_RESCALE_SLOPE = "0028|1053";

// 태그 문자열 읽기 : 사전에 태그가 없으면 빈 문자열, 있으면 앞뒤 공백을 지운 값
static std::string GetTag(const itk::MetaDataDictionary& dictionary, const char* tag)
{
    std::string value;
    if (!itk::ExposeMetaData<std::string>(dictionary, tag, value))
        return {};
    return std::string(TrimDicomString(value));
}

// 정수 여부 : Rescale 값이 정수이면 int16 HU로 손실 없이 담김
static bool IsWholeNumber(double value)
{
    return std::abs(value - std::round(value)) < 1e-6;
}

std::vector<DicomSeriesInfo> FindDicomSeries(const std::filesystem::path& root)
{
    std::vector<DicomSeriesInfo> result;
    std::error_code error;
    if (!std::filesystem::is_directory(root, error))
    {
        std::cerr << "ERROR::DICOM::NOT_A_DIRECTORY: " << root.string() << '\n';
        return result;
    }

    // ITK 예외 처리 : ITK는 실패를 itk::ExceptionObject 예외로 알림
    try
    {
        // 시리즈 파일 목록 생성기 : 재귀 검색과 세부 구분을 켠 뒤 폴더를 지정 (SetDirectory가 곧바로 검색을 시작하므로 순서가 중요)
        auto nameGenerator = itk::GDCMSeriesFileNames::New();
        nameGenerator->SetUseSeriesDetails(true);
        nameGenerator->SetRecursive(true);
        nameGenerator->SetDirectory(root.string());

        for (const std::string& seriesId : nameGenerator->GetSeriesUIDs())
        {
            DicomSeriesInfo info;
            info.SeriesId = seriesId;
            info.FileNames = nameGenerator->GetFileNames(seriesId);
            if (info.FileNames.empty())
                continue;
            info.Directory = std::filesystem::path(info.FileNames.front()).parent_path();

            // 첫 파일 헤더 읽기 : 목록에 보여 줄 Modality와 설명만 (픽셀은 읽지 않음)
            auto io = itk::GDCMImageIO::New();
            io->SetFileName(info.FileNames.front());
            io->ReadImageInformation();
            const itk::MetaDataDictionary& dictionary = io->GetMetaDataDictionary();
            info.Modality = GetTag(dictionary, TAG_MODALITY);
            info.SeriesDescription = GetTag(dictionary, TAG_SERIES_DESCRIPTION);

            result.push_back(std::move(info));
        }
    }
    catch (const itk::ExceptionObject& exception)
    {
        std::cerr << "ERROR::DICOM::SCAN_FAILED: " << exception.GetDescription() << '\n';
        return {};
    }

    std::cout << "Found " << result.size() << " DICOM series under " << root.string() << '\n';
    return result;
}

std::optional<DicomVolume> LoadDicomSeries(const DicomSeriesInfo& series, std::atomic<float>* progress)
{
    if (series.FileNames.empty())
    {
        std::cerr << "ERROR::DICOM::EMPTY_SERIES\n";
        return std::nullopt;
    }

    try
    {
        // 시리즈 리더 : 정렬된 파일 목록을 슬라이스 순서대로 읽어 3D 이미지 하나로 쌓음
        auto io = itk::GDCMImageIO::New();
        auto reader = itk::ImageSeriesReader<CtImageType>::New();
        reader->SetImageIO(io);
        reader->SetFileNames(series.FileNames);
        reader->SetMetaDataDictionaryArrayUpdate(true);

        // 진행률 관찰자 : 리더가 ProgressEvent를 보낼 때마다 0~1 진행률을 atomic에 저장
        if (progress != nullptr)
        {
            progress->store(0.0f);
            const auto* readerPtr = reader.GetPointer();
            reader->AddObserver(itk::ProgressEvent(), [progress, readerPtr](const itk::EventObject&)
                                { progress->store(readerPtr->GetProgress()); });
        }

        reader->Update();
        const CtImageType* image = reader->GetOutput();

        // 기하 정보 옮기기 : ITK 이미지의 크기, 간격, 원점, 방향을 glm 타입으로
        DicomVolume volume;
        VolumeGeometry& geometry = volume.Geometry;
        const CtImageType::SizeType size = image->GetLargestPossibleRegion().GetSize();
        const CtImageType::SpacingType& spacing = image->GetSpacing();
        const CtImageType::PointType& origin = image->GetOrigin();
        const CtImageType::DirectionType& direction = image->GetDirection();
        for (int axis = 0; axis < 3; ++axis)
        {
            const auto a = static_cast<unsigned int>(axis);
            geometry.Dimensions[axis] = static_cast<int>(size[a]);
            geometry.Spacing[axis] = spacing[a];
            geometry.Origin[axis] = origin[a];
            for (int row = 0; row < 3; ++row)
                geometry.Direction[axis][row] = direction[static_cast<unsigned int>(row)][a];
        }

        // 복셀 복사 : ITK 버퍼를 std::vector<int16_t>로 복사 (x가 가장 빨리 변하는 같은 순서)
        const std::size_t voxelCount = static_cast<std::size_t>(size[0]) * size[1] * size[2];
        const CtPixelType* buffer = image->GetBufferPointer();
        volume.Voxels.assign(buffer, buffer + voxelCount);

        // 대표 태그 : 첫 슬라이스의 사전에서 Modality, 설명, Rescale, 권장 창
        const auto* dictionaries = reader->GetMetaDataDictionaryArray();
        if (dictionaries != nullptr && !dictionaries->empty() && (*dictionaries)[0] != nullptr)
        {
            const itk::MetaDataDictionary& first = *(*dictionaries)[0];
            volume.Modality = GetTag(first, TAG_MODALITY);
            volume.SeriesDescription = GetTag(first, TAG_SERIES_DESCRIPTION);
            volume.RescaleSlope = ParseDicomDecimal(GetTag(first, TAG_RESCALE_SLOPE)).value_or(1.0);
            volume.RescaleIntercept = ParseDicomDecimal(GetTag(first, TAG_RESCALE_INTERCEPT)).value_or(0.0);
            const std::optional<double> windowCenter = ParseDicomDecimal(GetTag(first, TAG_WINDOW_CENTER));
            const std::optional<double> windowWidth = ParseDicomDecimal(GetTag(first, TAG_WINDOW_WIDTH));
            if (windowCenter && windowWidth && *windowWidth >= MIN_WINDOW_WIDTH)
                volume.DefaultWindow = WindowLevel{ static_cast<float>(*windowCenter), static_cast<float>(*windowWidth) };
        }

        // 슬라이스 위치 검사 : 슬라이스별 IPP를 법선에 투영해 정렬, 간격을 확인하고, 문제가 있으면 경고
        if (dictionaries != nullptr && dictionaries->size() == size[2] && size[2] >= 2)
        {
            std::vector<glm::dvec3> positions;
            positions.reserve(dictionaries->size());
            for (const itk::MetaDataDictionary* dictionary : *dictionaries)
            {
                if (dictionary == nullptr)
                    break;
                if (const auto position = ParseDicomVector3(GetTag(*dictionary, TAG_IMAGE_POSITION)); position)
                    positions.push_back(*position);
            }

            if (positions.size() == dictionaries->size())
            {
                const glm::dvec3 normal = glm::normalize(glm::cross(geometry.Direction[0], geometry.Direction[1]));
                const SliceSpacingInfo spacingInfo = AnalyzeSliceSpacing(positions, normal);
                if (!spacingInfo.Ascending)
                    std::cerr << "WARNING::DICOM::SLICES_NOT_ASCENDING along the slice normal\n";
                if (!spacingInfo.Uniform)
                    std::cerr << "WARNING::DICOM::NON_UNIFORM_SLICE_SPACING min " << spacingInfo.MinSpacing << " mm, max "
                              << spacingInfo.MaxSpacing << " mm (missing slices?)\n";
            }
        }

        // 정밀도 경고 : Rescale 값이 정수가 아니면 int16 HU로 바꿀 때 소수점 아래가 잘림
        if (!IsWholeNumber(volume.RescaleSlope) || !IsWholeNumber(volume.RescaleIntercept))
            std::cerr << "WARNING::DICOM::NON_INTEGER_RESCALE slope " << volume.RescaleSlope << ", intercept "
                      << volume.RescaleIntercept << " (HU truncated to int16)\n";
        if (volume.Modality != "CT")
            std::cerr << "WARNING::DICOM::NOT_CT modality '" << volume.Modality << "' (values are not HU)\n";

        if (progress != nullptr)
            progress->store(1.0f);
        std::cout << "Loaded DICOM series: " << geometry.Dimensions.x << "x" << geometry.Dimensions.y << "x"
                  << geometry.Dimensions.z << ", spacing (" << geometry.Spacing.x << ", " << geometry.Spacing.y << ", "
                  << geometry.Spacing.z << ") mm, " << volume.Modality << ", slope " << volume.RescaleSlope
                  << ", intercept " << volume.RescaleIntercept << '\n';
        return volume;
    }
    catch (const itk::ExceptionObject& exception)
    {
        std::cerr << "ERROR::DICOM::LOAD_FAILED: " << exception.GetDescription() << '\n';
    }
    catch (const std::bad_alloc&)
    {
        std::cerr << "ERROR::DICOM::OUT_OF_MEMORY\n";
    }
    return std::nullopt;
}
