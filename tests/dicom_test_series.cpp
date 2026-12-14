#include "dicom_test_series.h"

#include <itkGDCMImageIO.h>
#include <itkImage.h>
#include <itkImageFileWriter.h>
#include <itkImageRegionIteratorWithIndex.h>
#include <itkMetaDataObject.h>

#include <cstdint>
#include <cstdio>
#include <iostream>

// 슬라이스 이미지 타입 : z 크기가 1인 3D 이미지
using SlicePixelType = std::int16_t;
using SliceImageType = itk::Image<SlicePixelType, 3>;

// 테스트용 UID 접두사 : 실제 기관 UID와 겹치지 않게 예시용 루트를 씀
constexpr const char* UID_ROOT = "1.2.826.0.1.3680043.2.1125.99";

int SyntheticHU(int i, int j, int k)
{
    // 위치마다 다른 값 : 공기(-1000)부터 뼈(수백)까지 걸치도록 i, j, k에 다른 기울기를 줌
    return -1000 + i * 37 + j * 101 + k * 211;
}

bool WriteSyntheticSeries(const std::filesystem::path& directory, const SyntheticSeriesSpec& spec)
{
    const std::string studyUid = std::string(UID_ROOT) + ".1";
    const std::string seriesUid = std::string(UID_ROOT) + ".2";

    try
    {
        for (int k = 0; k < spec.Slices; ++k)
        {
            // 슬라이스 이미지 : 크기, 간격, 원점(k번째 슬라이스 위치), 단위 방향
            auto image = SliceImageType::New();
            SliceImageType::SizeType size;
            size[0] = static_cast<itk::SizeValueType>(spec.Columns);
            size[1] = static_cast<itk::SizeValueType>(spec.Rows);
            size[2] = 1;
            image->SetRegions(SliceImageType::RegionType(size));
            image->Allocate();

            SliceImageType::SpacingType spacing;
            spacing[0] = spec.Spacing.x;
            spacing[1] = spec.Spacing.y;
            spacing[2] = spec.Spacing.z;
            image->SetSpacing(spacing);

            SliceImageType::PointType origin;
            origin[0] = spec.Origin.x;
            origin[1] = spec.Origin.y;
            origin[2] = spec.Origin.z + k * spec.Spacing.z;
            image->SetOrigin(origin);

            // 픽셀 채우기 : 정답 HU (GDCMImageIO가 절편 태그를 보고 저장값으로 바꿔 씀)
            itk::ImageRegionIteratorWithIndex<SliceImageType> it(image, image->GetLargestPossibleRegion());
            for (it.GoToBegin(); !it.IsAtEnd(); ++it)
            {
                const SliceImageType::IndexType index = it.GetIndex();
                it.Set(static_cast<SlicePixelType>(
                    SyntheticHU(static_cast<int>(index[0]), static_cast<int>(index[1]), k)));
            }

            // 태그 : 같은 Study/Series UID(한 시리즈로 묶이게), 슬라이스마다 다른 SOP Instance UID
            itk::MetaDataDictionary dictionary;
            itk::EncapsulateMetaData<std::string>(dictionary, "0008|0060", "CT");
            itk::EncapsulateMetaData<std::string>(dictionary, "0008|0016", "1.2.840.10008.5.1.4.1.1.2");
            itk::EncapsulateMetaData<std::string>(dictionary, "0008|0018",
                                                  std::string(UID_ROOT) + ".3." + std::to_string(k + 1));
            itk::EncapsulateMetaData<std::string>(dictionary, "0008|103e", "Synthetic test series");
            itk::EncapsulateMetaData<std::string>(dictionary, "0020|000d", studyUid);
            itk::EncapsulateMetaData<std::string>(dictionary, "0020|000e", seriesUid);
            itk::EncapsulateMetaData<std::string>(dictionary, "0020|0013", std::to_string(k + 1));
            itk::EncapsulateMetaData<std::string>(dictionary, "0028|1050", "40");
            itk::EncapsulateMetaData<std::string>(dictionary, "0028|1051", "400");
            itk::EncapsulateMetaData<std::string>(dictionary, "0028|1052", std::to_string(spec.RescaleIntercept));
            itk::EncapsulateMetaData<std::string>(dictionary, "0028|1053", "1");
            image->SetMetaDataDictionary(dictionary);

            // 파일 이름 : 위치 순서와 반대(ReverseFileNames)로 번호를 매김
            const int fileNumber = spec.ReverseFileNames ? spec.Slices - 1 - k : k;
            char fileName[32];
            std::snprintf(fileName, sizeof(fileName), "slice_%03d.dcm", fileNumber);

            // 쓰기 : KeepOriginalUIDOn이면 GDCMImageIO가 UID를 새로 만들지 않고 사전의 값을 씀
            auto io = itk::GDCMImageIO::New();
            io->KeepOriginalUIDOn();
            auto writer = itk::ImageFileWriter<SliceImageType>::New();
            writer->SetImageIO(io);
            writer->SetInput(image);
            writer->SetFileName((directory / fileName).string());
            writer->Update();
        }
    }
    catch (const itk::ExceptionObject& exception)
    {
        std::cerr << "Failed to write synthetic series: " << exception.GetDescription() << '\n';
        return false;
    }
    return true;
}
