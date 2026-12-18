#pragma once

#include "gl/mesh.h"
#include "gl/shader.h"
#include "medical/dicom_volume.h"
#include "medical/measurement.h"
#include "medical/slice_plane.h"
#include "medical/slice_settings.h"
#include "medical/volume_geometry.h"
#include "volume/volume_texture.h"

#include <glm/glm.hpp>

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

class SliceView;

// 복셀 조회 결과 : 화면의 한 점이 가리키는 복셀의 번호, 환자 좌표, HU
struct VoxelProbe
{
    glm::ivec3 Index;               // 복셀 번호 (i, j, k)
    glm::dvec3 PatientPosition;     // 복셀 중심의 LPS 좌표 mm
    int HU;                         // 복셀 값
};

// 화면 위의 선분 : 측정의 시작점과 끝점이 놓이는 FBO 픽셀 위치
struct ScreenSegment
{
    glm::vec2 Start;
    glm::vec2 End;
};

// 단면 렌더러 : DICOM 볼륨의 축상·관상·시상 단면을 Window/Level을 적용해 각 SliceView의 FBO에 그림. 십자선과 측정도 관리
class SliceRenderer
{
public:
    // 단면 렌더러 생성 : resourceDir 아래 단면 셰이더를 읽고 사각형 메시를 만듬. 실패하면 std::nullopt
    [[nodiscard]] static std::optional<SliceRenderer> Create(const std::filesystem::path& resourceDir);

    // 볼륨 지정 : 새 볼륨을 3D 텍스처로 올리고 세 단면의 평면을 정함. 십자선은 볼륨 가운데, 창은 DICOM 권장값(없으면 첫 프리셋)으로 초기화하고 측정은 지움
    // views : 단면 크기(mm)를 알려 주고 화면 맞춤을 예약할 단면 뷰들
    // 반환값 : 텍스처를 만들지 못하면 false (이전 볼륨도 비워짐)
    [[nodiscard]] bool SetVolume(std::shared_ptr<const DicomVolume> newVolume, std::vector<SliceView>& views);

    // 설정 반영 : 범위를 벗어난 값을 바로잡고, 보간 방식이 바뀌었으면 텍스처 필터를 바꿈 (프레임마다 한 번, 그리기 전에)
    void Update();

    // 그리기 : view의 방향에 맞는 현재 단면을 view의 FBO에 그림. 볼륨이 없으면 배경만 지움. 끝나면 기본 프레임버퍼로 되돌림
    void Render(const SliceView& view) const;

    // 단면 명령 : 한 방향의 단면 번호를 옮기거나 직접 지정 (십자선의 그 축 값이 바뀜)
    void ScrollSlice(SliceAxis axis, int delta);
    void SetSlice(SliceAxis axis, int index);

    // 창 명령 : 드래그로 Window/Level 조절, 값 직접 지정
    void AdjustWindowLevel(float dxPixels, float dyPixels);
    void SetWindowLevel(const WindowLevel& window);

    // 십자선 명령 : view의 FBO 픽셀 (px, py)가 가리키는 복셀로 십자선을 옮김. 단면 밖이면 가장 가까운 가장자리 복셀
    void MoveCrosshair(const SliceView& view, float px, float py);

    // 십자선 화면 위치 : view에서 십자선이 놓이는 FBO 픽셀 (볼륨이 없으면 std::nullopt)
    [[nodiscard]] std::optional<glm::vec2> GetCrosshairPosition(const SliceView& view) const;

    // 측정 명령 : view의 FBO 픽셀에서 측정을 시작하고, 끌고, 끝냄
    void BeginMeasurement(const SliceView& view, MeasurementType type, float px, float py);
    void UpdateMeasurement(const SliceView& view, float px, float py);
    void FinishMeasurement();

    // 측정 목록 : 결과를 읽거나 지울 때 씀
    [[nodiscard]] MeasurementList& GetMeasurements() { return measurements; }
    [[nodiscard]] const MeasurementList& GetMeasurements() const { return measurements; }

    // 측정 화면 위치 : 측정이 view에 지금 보이는 단면 위에 있으면 두 점의 FBO 픽셀 위치, 아니면 std::nullopt
    [[nodiscard]] std::optional<ScreenSegment> GetMeasurementSegment(const SliceView& view, const Measurement& item) const;

    // 복셀 조회 : view의 FBO 픽셀 (px, py)가 가리키는 현재 단면의 복셀. 단면 밖이거나 볼륨이 없으면 std::nullopt
    [[nodiscard]] std::optional<VoxelProbe> Probe(const SliceView& view, float px, float py) const;

    // 화면 방향 글자 : axis 단면에서 화면 상하좌우가 환자의 어느 쪽인지 (볼륨이 없으면 std::nullopt)
    [[nodiscard]] std::optional<OrientationLabels> GetOrientationLabels(SliceAxis axis) const;

    [[nodiscard]] const std::shared_ptr<const DicomVolume>& GetVolume() const { return volume; }
    [[nodiscard]] int GetSliceCount(SliceAxis axis) const;
    [[nodiscard]] int GetSliceIndex(SliceAxis axis) const;

    // 단면 설정 : UI가 직접 읽고 바꾸는 설정 구조체
    [[nodiscard]] SliceSettings& GetSettings() { return settings; }
    [[nodiscard]] const SliceSettings& GetSettings() const { return settings; }

private:
    SliceRenderer(Shader shader, Mesh quad);

    // 단면 평면 조회 : axis 방향의 평면 (볼륨을 지정한 뒤에만 의미가 있음)
    [[nodiscard]] const SlicePlane& GetPlane(SliceAxis axis) const { return planes[AxisIndex(axis)]; }

    Shader sliceShader;
    Mesh quadMesh;
    std::optional<VolumeTexture> volumeTexture;
    std::shared_ptr<const DicomVolume> volume;

    // 세 단면의 평면 : AxisIndex 순서. 볼륨을 지정할 때 정해짐
    std::array<SlicePlane, 3> planes;
    SliceSettings settings;
    MeasurementList measurements;
    // 텍스처에 설정된 필터가 선형인지
    bool uploadedLinear = true;
};
