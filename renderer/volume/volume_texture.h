#pragma once

#include <glad/gl.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>

// 볼륨 텍스처 : int16 HU 격자 전체를 담는 3D 텍스처 (GL_TEXTURE_3D, GL_R16_SNORM)
class VolumeTexture
{
public:
    // 볼륨 텍스처 생성 : dimensions(열, 행, 슬라이스 수) 크기의 HU 배열을 올림. GPU 한계를 넘거나 메모리가 모자라면 std::nullopt
    // voxels : x가 가장 빨리 변하는 순서의 HU 배열 (DicomVolume::Voxels와 같은 순서)
    [[nodiscard]] static std::optional<VolumeTexture> Create(const glm::ivec3& dimensions, const std::int16_t* voxels);

    // 보간 방식 설정 : GL_LINEAR(이웃 복셀 8개를 섞음) 또는 GL_NEAREST(가장 가까운 복셀 하나)
    void SetFilter(GLint filter) const;

    ~VolumeTexture();

    // 복사 금지 : GL 텍스처 ID를 두 객체가 나눠 갖지 못함
    VolumeTexture(const VolumeTexture&) = delete;
    VolumeTexture& operator=(const VolumeTexture&) = delete;

    // 이동 허용 : ID의 소유권을 다른 객체로 넘기고 원래 객체는 0으로 비움
    VolumeTexture(VolumeTexture&& other) noexcept;
    VolumeTexture& operator=(VolumeTexture&& other) noexcept;

    // 텍스처 바인딩 : unit번 텍스처 유닛의 GL_TEXTURE_3D에 연결 (셰이더에서는 sampler3D)
    void Bind(unsigned int unit) const;

private:
    // 내부 생성자 : 업로드까지 끝난 텍스처 ID로만 객체를 만듦
    explicit VolumeTexture(GLuint textureID);

    GLuint ID = 0;
};
