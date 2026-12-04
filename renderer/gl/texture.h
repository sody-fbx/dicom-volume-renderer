#pragma once

#include <glad/gl.h>

#include <filesystem>
#include <optional>

// 2D 텍스처 : 이미지 파일을 GL 텍스처로 올리고, 지정한 텍스처 유닛에 바인딩
class Texture
{
public:
    // 텍스처 로딩 : 이미지 파일을 읽어 텍스처를 만들고 mipmap까지 생성, 실패하면 std::nullopt를 반환
    [[nodiscard]] static std::optional<Texture> Load(const std::filesystem::path& path,
                                                     GLint wrapMode = GL_REPEAT,
                                                     bool flipVertically = true);

    ~Texture();

    // 복사 금지 : GL 텍스처 ID를 두 객체가 나눠 갖지 못함
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // 이동 허용 : ID의 소유권을 다른 객체로 넘기고 원래 객체는 0으로 비움
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    // 텍스처 바인딩 : unit번 텍스처 유닛을 활성화하고 이 텍스처를 GL_TEXTURE_2D에 연결
    void Bind(unsigned int unit) const;

    [[nodiscard]] GLuint GetID() const { return ID; }
    [[nodiscard]] int GetWidth() const { return width; }
    [[nodiscard]] int GetHeight() const { return height; }

private:
    // 내부 생성자 : 업로드까지 끝난 텍스처 ID로만 객체를 만듬
    Texture(GLuint textureID, int textureWidth, int textureHeight);

    GLuint ID = 0;
    int width = 0;
    int height = 0;
};
