#pragma once

#include <glad/gl.h>

#include <optional>

// 프레임버퍼(FBO) : 색 텍스처 + 깊이/스텐실 렌더버퍼를 붙인 오프스크린 렌더 타깃
class Framebuffer
{
public:
    // 프레임버퍼 생성 : width * height 픽셀 크기로 FBO와 첨부물을 생성, 완성(complete)되지 않으면 std::nullopt를 반환
    [[nodiscard]] static std::optional<Framebuffer> Create(int width, int height);

    ~Framebuffer();

    // 복사 금지 : FBO, 텍스처, RBO를 두 객체가 나눠 갖지 못함
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    // 이동 허용 : 핸들 세 개의 소유권을 넘기고 원래 객체는 0으로 비움
    Framebuffer(Framebuffer&& other) noexcept;
    Framebuffer& operator=(Framebuffer&& other) noexcept;

    // 크기 변경 : 크기가 달라졌을 때만 색 텍스처와 RBO의 저장 공간을 새 크기로 다시 잡음. 완성되지 않으면 false
    bool Resize(int newWidth, int newHeight);

    // 그리기 대상 지정 : 이 FBO를 바인딩하고 뷰포트를 FBO 전체로 맞춤
    void Bind() const;

    // 기본 프레임버퍼로 복귀 : 창의 back buffer(ID 0)를 다시 그리기/읽기 대상으로 지정
    static void BindDefault();

    // 색 텍스처 바인딩 : 텍스처 유닛에 색 첨부 텍스처를 연결(후처리 셰이더가 샘플링)
    void BindColorTexture(unsigned int unit) const;

    [[nodiscard]] GLuint GetColorTexture() const { return textureColorbuffer; }
    [[nodiscard]] int GetWidth() const { return width; }
    [[nodiscard]] int GetHeight() const { return height; }

private:
    // 내부 생성자 : 이미 만들어 둔 GL 핸들로만 객체를 만듬
    Framebuffer(GLuint fbo, GLuint colorTexture, GLuint rbo);

    // 저장 공간 할당 : 색 텍스처와 RBO에 width * height 저장 공간을 잡고 완성도를 검사
    [[nodiscard]] bool AllocateStorage(int newWidth, int newHeight);

    // GL 객체 해제 : 가진 핸들을 지우고 0으로 비움 (소멸자와 이동 대입이 같이 씀)
    void Release();

    // 핸들 이름
    GLuint FBO = 0;
    GLuint textureColorbuffer = 0;
    GLuint RBO = 0;
    int width = 0;
    int height = 0;
};
