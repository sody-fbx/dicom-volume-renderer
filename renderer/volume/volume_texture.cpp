#include "volume/volume_texture.h"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <utility>

// 16비트 행 정렬 : int16 복셀은 2바이트라서 한 줄이 항상 2의 배수 바이트
constexpr GLint R16_UNPACK_ALIGNMENT = 2;

std::optional<VolumeTexture> VolumeTexture::Create(const glm::ivec3& dimensions, const std::int16_t* voxels)
{
    // 크기 검사 : 이 GPU가 허용하는 3D 텍스처 한 변의 최대 길이와 비교
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE, &maxSize);
    if (std::min({ dimensions.x, dimensions.y, dimensions.z }) < 1 ||
        std::max({ dimensions.x, dimensions.y, dimensions.z }) > maxSize)
    {
        std::cerr << "ERROR::VOLUME_TEXTURE::UNSUPPORTED_SIZE: " << dimensions.x << "x" << dimensions.y << "x"
                  << dimensions.z << " (GL_MAX_3D_TEXTURE_SIZE " << maxSize << ")\n";
        return std::nullopt;
    }

    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_3D, textureID);

    // 샘플링 설정 : 세 축 모두 가장자리 값으로 고정, mipmap 없이 선형 필터
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 오류 비우기 : 업로드 직후의 glGetError가 이전 호출의 오류를 돌려주지 않게 함
    while (glGetError() != GL_NO_ERROR)
    {
    }

    // 복셀 업로드 : HU 배열 전체를 한 번에 올림
    glPixelStorei(GL_UNPACK_ALIGNMENT, R16_UNPACK_ALIGNMENT);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R16_SNORM, dimensions.x, dimensions.y, dimensions.z, 0, GL_RED, GL_SHORT, voxels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    const GLenum error = glGetError();
    glBindTexture(GL_TEXTURE_3D, 0);

    // 실패 처리 : 수백 MB 할당은 실패할 수 있으므로 텍스처를 지우고 알림
    if (error != GL_NO_ERROR)
    {
        std::cerr << "ERROR::VOLUME_TEXTURE::UPLOAD_FAILED: GL error 0x" << std::hex << error << std::dec << '\n';
        glDeleteTextures(1, &textureID);
        return std::nullopt;
    }

    const std::size_t bytes = static_cast<std::size_t>(dimensions.x) * static_cast<std::size_t>(dimensions.y) *
                              static_cast<std::size_t>(dimensions.z) * sizeof(std::int16_t);
    std::cout << "Uploaded volume texture " << dimensions.x << "x" << dimensions.y << "x" << dimensions.z << " ("
              << bytes / (1024 * 1024) << " MiB, GL_R16_SNORM, GL_MAX_3D_TEXTURE_SIZE " << maxSize << ")\n";
    return VolumeTexture(textureID);
}

void VolumeTexture::SetFilter(GLint filter) const
{
    glBindTexture(GL_TEXTURE_3D, ID);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, filter);
    glBindTexture(GL_TEXTURE_3D, 0);
}

VolumeTexture::VolumeTexture(GLuint textureID)
    : ID(textureID)
{
}

VolumeTexture::~VolumeTexture()
{
    // 텍스처 삭제 : 이동해서 비워진 객체(ID == 0)는 아무것도 하지 않음
    if (ID != 0)
        glDeleteTextures(1, &ID);
}

VolumeTexture::VolumeTexture(VolumeTexture&& other) noexcept
    : ID(std::exchange(other.ID, 0))
{
}

VolumeTexture& VolumeTexture::operator=(VolumeTexture&& other) noexcept
{
    // 이동 대입 : 갖고 있던 텍스처를 지우고 상대의 ID를 가져옴
    if (this != &other)
    {
        if (ID != 0)
            glDeleteTextures(1, &ID);
        ID = std::exchange(other.ID, 0);
    }
    return *this;
}

void VolumeTexture::Bind(unsigned int unit) const
{
    // 유닛 선택 후 바인딩 : 같은 유닛이라도 GL_TEXTURE_2D와 GL_TEXTURE_3D는 따로 바인딩됨
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_3D, ID);
}
