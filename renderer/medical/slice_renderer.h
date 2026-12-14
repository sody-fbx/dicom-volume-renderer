#pragma once

#include "gl/mesh.h"
#include "gl/shader.h"
#include "gl/texture.h"
#include "medical/dicom_volume.h"
#include "medical/slice_settings.h"
#include "medical/volume_geometry.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <memory>
#include <optional>

class SliceView;

// 복셀 조회 결과 : 화면의 한 점이 가리키는 복셀의 번호, 환자 좌표, HU
struct VoxelProbe
{
    glm::ivec3 Index;               // 복셀 번호 (i, j, k)
    glm::dvec3 PatientPosition;     // 복셀 중심의 LPS 좌표 mm
    int HU;                         // 복셀 값
};

// 단면 렌더러 : DICOM 볼륨의 축상 단면 하나를 Window/Level을 적용해 SliceView의 FBO에 그림
class SliceRenderer
{
public:
    // 단면 렌더러 생성 : resourceDir 아래 단면 셰이더를 읽고 사각형 메시를 만듬. 실패하면 std::nullopt
    [[nodiscard]] static std::optional<SliceRenderer> Create(const std::filesystem::path& resourceDir);

    // 볼륨 지정 : 새 볼륨으로 바꾸고 텍스처를 그 크기로 다시 만듬. 단면은 가운데, 창은 DICOM 권장값(없으면 첫 프리셋)으로 초기화
    // view : 단면 크기(mm)를 알려 주고 화면 맞춤을 예약할 단면 뷰
    void SetVolume(std::shared_ptr<const DicomVolume> newVolume, SliceView& view);

    // 설정 반영 : 범위를 벗어난 값을 바로잡고, 단면 번호나 보간 방식이 바뀌었으면 텍스처를 갱신 (프레임마다 한 번, 그리기 전에)
    void Update();

    // 그리기 : 현재 단면을 view의 FBO에 그림. 볼륨이 없으면 배경만 지움. 끝나면 기본 프레임버퍼로 되돌림
    void Render(const SliceView& view) const;

    // 단면 명령 : 휠, 키로 단면 이동, 드래그로 Window/Level 조절, 값 직접 지정
    void ScrollSlice(int delta);
    void SetSlice(int index);
    void AdjustWindowLevel(float dxPixels, float dyPixels);
    void SetWindowLevel(const WindowLevel& window);

    // 복셀 조회 : view의 FBO 픽셀 (px, py)가 가리키는 현재 단면의 복셀. 단면 밖이거나 볼륨이 없으면 std::nullopt
    [[nodiscard]] std::optional<VoxelProbe> Probe(const SliceView& view, float px, float py) const;

    // 화면 방향 글자 : 현재 단면에서 화면 상하좌우가 환자의 어느 쪽인지 (볼륨이 없으면 std::nullopt)
    [[nodiscard]] std::optional<OrientationLabels> GetOrientationLabels() const;

    [[nodiscard]] const std::shared_ptr<const DicomVolume>& GetVolume() const { return volume; }
    [[nodiscard]] int GetSliceCount() const;

    // 단면 설정 : UI가 직접 읽고 바꾸는 설정 구조체
    [[nodiscard]] SliceSettings& GetSettings() { return settings; }
    [[nodiscard]] const SliceSettings& GetSettings() const { return settings; }

private:
    SliceRenderer(Shader shader, Mesh quad);

    // 단면 업로드 : settings.SliceIndex번 슬라이스의 HU를 텍스처에 올림
    void UploadSlice();

    Shader sliceShader;
    Mesh quadMesh;
    std::optional<Texture> sliceTexture;
    std::shared_ptr<const DicomVolume> volume;

    SliceSettings settings;
    SliceFlip flip;                     // 표준 방향(왼쪽 R, 위 A)으로 보이게 뒤집을 축. 볼륨을 지정할 때 정해짐
    int uploadedSlice = -1;             // 텍스처에 올라가 있는 단면 번호 (-1 = 없음)
    bool uploadedLinear = true;         // 텍스처에 설정된 필터가 선형인지
};
