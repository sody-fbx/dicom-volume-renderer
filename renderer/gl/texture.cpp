#include "gl/texture.h"

// stb_image 구현 : 헤더 전용 라이브러리의 구현을 이 파일에서 한 번만 컴파일
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>
#include <vector>

// 바이너리 파일 읽기 : 파일 전체를 바이트 배열로 읽고, 열지 못하면 std::nullopt를 반환
static std::optional<std::vector<unsigned char>> ReadBinaryFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::in | std::ios::binary);
    if (!file)
        return std::nullopt;
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::optional<Texture> Texture::Load(const std::filesystem::path& path, GLint wrapMode, bool flipVertically)
{
    const std::optional<std::vector<unsigned char>> fileBytes = ReadBinaryFile(path);
    if (!fileBytes || fileBytes->empty())
    {
        std::cerr << "ERROR::TEXTURE::FILE_NOT_FOUND: " << path.string() << '\n';
        return std::nullopt;
    }

    // 이미지 해석 : PNG/JPG를 픽셀 배열로 풀고, 채널 수(nrChannels)를 함께 얻음
    int imageWidth = 0;
    int imageHeight = 0;
	int nrChannels = 0;     // PNG/JPG는 1~4 채널이 가능
    stbi_set_flip_vertically_on_load(flipVertically ? 1 : 0);
    unsigned char* data = stbi_load_from_memory(fileBytes->data(), static_cast<int>(fileBytes->size()),
                                                &imageWidth, &imageHeight, &nrChannels, 0);
    if (data == nullptr)
    {
        std::cerr << "ERROR::TEXTURE::DECODE_FAILED: " << path.string() << " (" << stbi_failure_reason() << ")\n";
        return std::nullopt;
    }

    // 픽셀 형식 결정
	GLint internalFormat = GL_RGBA8;    // GPU 저장 형식. 기본값은 4채널 RGBA8
	GLenum format = GL_RGBA;            // 업로드 형식. 기본값은 4채널 RGBA
    switch (nrChannels)
    {
    case 1: internalFormat = GL_R8; format = GL_RED; break;
    case 2: internalFormat = GL_RG8; format = GL_RG; break;
    case 3: internalFormat = GL_RGB8; format = GL_RGB; break;
    default: break;
    }

    // 텍스처 생성 : 이름을 만들고 GL_TEXTURE_2D에 바인딩
    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // 샘플링 설정 : 반복 방식과 확대/축소 필터
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);     // 축소, Anti-aliasing
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);                   // 확대, Mipmap X

    // 픽셀 업로드 : 행 정렬을 1바이트로 바꾼 뒤 올리고 다시 기본값 4로 되돌림(기본적으로 한 줄이 4바이트 배수)
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, imageWidth, imageHeight, 0, format, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // mipmap 생성 : 0단계 이미지를 반씩 줄인 단계들을 GPU가 생성
    glGenerateMipmap(GL_TEXTURE_2D);

    // 1채널 확장 : R8 텍스처를 회색으로 보이게 G, B 채널이 R을 따라 읽도록 설정
    if (nrChannels == 1)
    {
        const GLint swizzle[] = { GL_RED, GL_RED, GL_RED, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(data);

    std::cout << "Loaded texture " << path.filename().string() << " (" << imageWidth << "x" << imageHeight << ", "
              << nrChannels << " ch)\n";
    return Texture(textureID, imageWidth, imageHeight);
}

// 16비트 행 정렬 : int16 픽셀은 2바이트라서 한 줄이 항상 2의 배수 바이트
constexpr GLint R16_UNPACK_ALIGNMENT = 2;

Texture Texture::CreateR16Snorm(int textureWidth, int textureHeight, const GLshort* data)
{
    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // 샘플링 설정 : 가장자리 밖은 늘리지 않고 고정, mipmap 없이 선형 필터
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 픽셀 업로드 : 내부 형식 GL_R16_SNORM, 업로드 형식 GL_RED + GL_SHORT
    glPixelStorei(GL_UNPACK_ALIGNMENT, R16_UNPACK_ALIGNMENT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16_SNORM, textureWidth, textureHeight, 0, GL_RED, GL_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glBindTexture(GL_TEXTURE_2D, 0);
    return Texture(textureID, textureWidth, textureHeight);
}

void Texture::UpdateR16Snorm(const GLshort* data) const
{
    glBindTexture(GL_TEXTURE_2D, ID);
    glPixelStorei(GL_UNPACK_ALIGNMENT, R16_UNPACK_ALIGNMENT);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_SHORT, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Texture::SetFilter(GLint filter) const
{
    glBindTexture(GL_TEXTURE_2D, ID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glBindTexture(GL_TEXTURE_2D, 0);
}

Texture::Texture(GLuint textureID, int textureWidth, int textureHeight)
    : ID(textureID), width(textureWidth), height(textureHeight)
{
}

Texture::~Texture()
{
    // 텍스처 삭제 : 이동해서 비워진 객체(ID == 0)는 아무것도 하지 않음
    if (ID != 0)
        glDeleteTextures(1, &ID);
}

Texture::Texture(Texture&& other) noexcept
    : ID(std::exchange(other.ID, 0)), width(other.width), height(other.height)
{
}

Texture& Texture::operator=(Texture&& other) noexcept
{
    // 이동 대입 : 내가 갖고 있던 텍스처를 지우고 상대의 ID를 가져옴
    if (this != &other)
    {
        if (ID != 0)
            glDeleteTextures(1, &ID);
        ID = std::exchange(other.ID, 0);
        width = other.width;
        height = other.height;
    }
    return *this;
}

void Texture::Bind(unsigned int unit) const
{
    // 유닛 선택 후 바인딩 : glActiveTexture로 고른 유닛에 glBindTexture가 연결됨
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, ID);
}
