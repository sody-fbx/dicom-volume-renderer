#include "gl/framebuffer.h"

#include <iostream>
#include <utility>

std::optional<Framebuffer> Framebuffer::Create(int width, int height)
{
    // FBO 생성 : 첨부물이 하나도 없는 빈 프레임버퍼 객체
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    // 색 첨부 텍스처 : 그린 결과를 나중에 샘플링(후처리, ImGui 표시)할 수 있게 텍스처로 만듬
    GLuint colorTexture = 0;
    glGenTextures(1, &colorTexture);
    glBindTexture(GL_TEXTURE_2D, colorTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);

    // 깊이, 스텐실 렌더버퍼 : 깊이 테스트용. 샘플링하지 않으므로 텍스처 대신 렌더버퍼
    GLuint rbo = 0;
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rbo);

    // 저장 공간 할당과 완성도 검사 : 실패하면 만든 객체를 정리하고 nullopt
    Framebuffer framebuffer(fbo, colorTexture, rbo);
    const bool complete = framebuffer.AllocateStorage(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
        return std::nullopt;
    return framebuffer;
}

Framebuffer::Framebuffer(GLuint fbo, GLuint colorTexture, GLuint rbo)
    : FBO(fbo), textureColorbuffer(colorTexture), RBO(rbo)
{
}

Framebuffer::~Framebuffer()
{
    Release();
}

Framebuffer::Framebuffer(Framebuffer&& other) noexcept
    : FBO(std::exchange(other.FBO, 0)),
      textureColorbuffer(std::exchange(other.textureColorbuffer, 0)),
      RBO(std::exchange(other.RBO, 0)),
      width(std::exchange(other.width, 0)),
      height(std::exchange(other.height, 0))
{
}

Framebuffer& Framebuffer::operator=(Framebuffer&& other) noexcept
{
    // 이동 대입 : 내가 갖고 있던 객체를 지우고 상대의 핸들을 가져옴
    if (this != &other)
    {
        Release();
        FBO = std::exchange(other.FBO, 0);
        textureColorbuffer = std::exchange(other.textureColorbuffer, 0);
        RBO = std::exchange(other.RBO, 0);
        width = std::exchange(other.width, 0);
        height = std::exchange(other.height, 0);
    }
    return *this;
}

bool Framebuffer::Resize(int newWidth, int newHeight)
{
    if (newWidth == width && newHeight == height)
        return true;

    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    const bool complete = AllocateStorage(newWidth, newHeight);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return complete;
}

bool Framebuffer::AllocateStorage(int newWidth, int newHeight)
{
    // 최소 크기 : 0 * 0 저장 공간은 FBO를 불완전하게 만드므로 1픽셀 이상으로 맞춤
    width = newWidth > 0 ? newWidth : 1;
    height = newHeight > 0 ? newHeight : 1;

    // 색 저장 공간 : RGBA 8비트. 데이터 포인터가 nullptr이면 메모리만 잡고 내용은 비워 둠
    glBindTexture(GL_TEXTURE_2D, textureColorbuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);

    // 깊이, 스텐실 저장 공간 : 깊이 24비트 + 스텐실 8비트를 한 픽셀(32비트)에 묶은 형식
    glBindRenderbuffer(GL_RENDERBUFFER, RBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    // 완성도 검사 : 첨부물 크기, 형식이 맞아야 이 FBO에 그릴 수 있음
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        std::cerr << "ERROR::FRAMEBUFFER::NOT_COMPLETE: status 0x" << std::hex << status << std::dec << " (" << width
                  << "x" << height << ")\n";
        return false;
    }
    return true;
}

void Framebuffer::Bind() const
{
    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    glViewport(0, 0, width, height);
}

void Framebuffer::BindDefault()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Framebuffer::BindColorTexture(unsigned int unit) const
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, textureColorbuffer);
}

void Framebuffer::Release()
{
    // 삭제 순서 : FBO를 먼저 지워 첨부를 끊은 뒤 텍스처와 RBO를 지움. 이동해서 비워진 객체(핸들 0)는 아무것도 하지 않음
    if (FBO != 0)
        glDeleteFramebuffers(1, &FBO);
    if (textureColorbuffer != 0)
        glDeleteTextures(1, &textureColorbuffer);
    if (RBO != 0)
        glDeleteRenderbuffers(1, &RBO);
    FBO = 0;
    textureColorbuffer = 0;
    RBO = 0;
}
