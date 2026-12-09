#include "gl/debug_output.h"

#include <glad/gl.h>

#include <iostream>

// Source Debug 메시지 문자열 전환
static const char* SourceToString(GLenum source)
{
    switch (source)
    {
    case GL_DEBUG_SOURCE_API: return "API";
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM: return "Window System";
    case GL_DEBUG_SOURCE_SHADER_COMPILER: return "Shader Compiler";
    case GL_DEBUG_SOURCE_THIRD_PARTY: return "Third Party";
    case GL_DEBUG_SOURCE_APPLICATION: return "Application";
    default: return "Other";
    }
}

// Type Debug 메시지 문자열 전환
static const char* TypeToString(GLenum type)
{
    switch (type)
    {
    case GL_DEBUG_TYPE_ERROR: return "Error";
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: return "Deprecated Behaviour";
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR: return "Undefined Behaviour";
    case GL_DEBUG_TYPE_PORTABILITY: return "Portability";
    case GL_DEBUG_TYPE_PERFORMANCE: return "Performance";
    case GL_DEBUG_TYPE_MARKER: return "Marker";
    default: return "Other";
    }
}

// Severity Debug 메시지 문자열 전환
static const char* SeverityToString(GLenum severity)
{
    switch (severity)
    {
    case GL_DEBUG_SEVERITY_HIGH: return "high";
    case GL_DEBUG_SEVERITY_MEDIUM: return "medium";
    case GL_DEBUG_SEVERITY_LOW: return "low";
    default: return "notification";
    }
}

// Debug 콜백 : 드라이버가 보낸 메시지를 콘솔에 출력
static void GLAD_API_PTR DebugMessageCallback(GLenum source, GLenum type, GLuint id, GLenum severity,
                                              [[maybe_unused]] GLsizei length, const GLchar* message,
                                              [[maybe_unused]] const void* userParam)
{
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
        return;

    std::cerr << "[GL DEBUG] (" << id << ") " << SeverityToString(severity) << " | " << SourceToString(source)
              << " | " << TypeToString(type) << "\n    " << message << '\n';
}

bool EnableDebugOutput()
{
    // Debug Context 확인 : 컨텍스트 플래그에 Debug 비트가 있는지
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) == 0)
    {
        std::cout << "GL debug output: disabled (not a debug context)\n";
        return false;
    }

    // 확장 확인 : glad가 로딩할 때 기록한 KHR_debug 지원 여부
    if (!GLAD_GL_KHR_debug)
    {
        std::cout << "GL debug output: disabled (GL_KHR_debug not supported)\n";
        return false;
    }

    // 콜백 등록 : 동기 모드로 켜고, 모든 메시지를 받도록 필터 설정
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(DebugMessageCallback, nullptr);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);

    // 정보 메시지 끄기 : NVIDIA 131169("렌더버퍼 저장 공간을 할당했다")를 ID로 지정해 받지 않음
    const GLuint ignoredIds[] = { 131169 };
    glDebugMessageControl(GL_DEBUG_SOURCE_API, GL_DEBUG_TYPE_OTHER, GL_DONT_CARE, 1, ignoredIds, GL_FALSE);

    std::cout << "GL debug output: enabled (synchronous)\n";
    return true;
}
