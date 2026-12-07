#include "gl/shader.h"

#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>
#include <utility>

// 텍스트 파일 읽기 : 파일 전체를 문자열로 읽고, 열지 못하면 std::nullopt를 반환
static std::optional<std::string> ReadTextFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::in | std::ios::binary);
    if (!file)
    {
        std::cerr << "ERROR::SHADER::FILE_NOT_FOUND: " << path.string() << '\n';
        return std::nullopt;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// 셰이더 컴파일 오류 검사 : 컴파일(또는 링크) 결과를 확인 후 실패 로그를 출력
static bool CheckCompileErrors(GLuint object, const char* type, const std::filesystem::path& path)
{
    GLint success = 0;
    char infoLog[1024];
    // 종류 구분 : 셰이더인지 프로그램인지에 따라 다른 조회 함수를 사용
    if (std::string_view(type) != "PROGRAM")
    {
        glGetShaderiv(object, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            glGetShaderInfoLog(object, sizeof(infoLog), nullptr, infoLog);
            std::cerr << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << " (" << path.string() << ")\n"
                      << infoLog << '\n';
        }
    }
    else
    {
        glGetProgramiv(object, GL_LINK_STATUS, &success);
        if (!success)
        {
            glGetProgramInfoLog(object, sizeof(infoLog), nullptr, infoLog);
            std::cerr << "ERROR::PROGRAM_LINKING_ERROR (" << path.string() << ")\n" << infoLog << '\n';
        }
    }
    return success == GL_TRUE;
}

// 셰이더 하나 컴파일 : 소스를 셰이더 객체로 컴파일하고, 실패하면 객체를 지우고 0을 반환
static GLuint CompileShader(GLenum shaderType, const std::string& source, const char* typeName,
                            const std::filesystem::path& path)
{
    GLuint shader = glCreateShader(shaderType);
    const char* sourcePtr = source.c_str();
    glShaderSource(shader, 1, &sourcePtr, nullptr);
    glCompileShader(shader);
    if (!CheckCompileErrors(shader, typeName, path))
    {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

std::optional<Shader> Shader::Load(const std::filesystem::path& vertexPath,
                                   const std::filesystem::path& fragmentPath)
{
    // 소스 읽기 : 두 파일 중 하나라도 못 읽으면 바로 실패 처리
    const std::optional<std::string> vertexCode = ReadTextFile(vertexPath);
    const std::optional<std::string> fragmentCode = ReadTextFile(fragmentPath);
    if (!vertexCode || !fragmentCode)
        return std::nullopt;

    // 셰이더 컴파일 : 정점, 프래그먼트 셰이더를 각각 컴파일
    const GLuint vertex = CompileShader(GL_VERTEX_SHADER, *vertexCode, "VERTEX", vertexPath);
    const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, *fragmentCode, "FRAGMENT", fragmentPath);
    if (vertex == 0 || fragment == 0)
    {
        // 정리 : 하나만 성공했을 수 있으므로 남은 셰이더를 삭제 (glDeleteShader(0)은 아무것도 하지 않는다)
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return std::nullopt;
    }

    // 프로그램 링크 : 두 셰이더를 붙여 프로그램 생성
    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    // 셰이더 객체 삭제 : 링크가 끝나면 셰이더 객체는 더 필요 없음
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (!CheckCompileErrors(program, "PROGRAM", vertexPath))
    {
        glDeleteProgram(program);
        return std::nullopt;
    }

    // 성공 반환 : private 생성자로 Shader를 만들어 optional에 담아 반환
    return Shader(program);
}

Shader::Shader(GLuint programID)
    : ID(programID)
{
}

Shader::~Shader()
{
    // 프로그램 삭제 : 이동으로 비워진 객체(ID == 0)
    if (ID != 0)
        glDeleteProgram(ID);
}

// 이동 생성자 : 다른 셰이더의 프로그램 ID와 유니폼 캐시를 가져오고, 원래 객체는 0으로 비움
Shader::Shader(Shader&& other) noexcept
    : ID(std::exchange(other.ID, 0))
    , uniformLocations(std::move(other.uniformLocations))
{
}

// 이동 대입 : 내 프로그램을 먼저 지우고 다른 셰이더의 ID를 가져옴
Shader& Shader::operator=(Shader&& other) noexcept
{
    if (this != &other)
    {
        if (ID != 0)
            glDeleteProgram(ID);
        ID = std::exchange(other.ID, 0);
        uniformLocations = std::move(other.uniformLocations);
        other.uniformLocations.clear();
    }
    return *this;
}

void Shader::Use() const
{
    glUseProgram(ID);
}

GLint Shader::GetUniformLocation(const std::string& name) const
{
    // 유니폼 위치 캐시 조회 : 이미 찾아 둔 위치가 있으면 그대로 사용
    if (auto it = uniformLocations.find(name); it != uniformLocations.end())
        return it->second;

    // 유니폼 위치 질의 : GL에 위치를 묻고 캐시에 저장
    const GLint location = glGetUniformLocation(ID, name.c_str());
    if (location == -1)
        std::cerr << "WARNING::SHADER::UNIFORM_NOT_FOUND: " << name << '\n';
    uniformLocations.emplace(name, location);
    return location;
}

void Shader::SetBool(const std::string& name, bool value) const
{
    glUniform1i(GetUniformLocation(name), static_cast<int>(value));
}

void Shader::SetInt(const std::string& name, int value) const
{
    glUniform1i(GetUniformLocation(name), value);
}

void Shader::SetFloat(const std::string& name, float value) const
{
    glUniform1f(GetUniformLocation(name), value);
}

void Shader::SetVec2(const std::string& name, const glm::vec2& value) const
{
    glUniform2fv(GetUniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::SetVec3(const std::string& name, const glm::vec3& value) const
{
    glUniform3fv(GetUniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::SetVec4(const std::string& name, const glm::vec4& value) const
{
    glUniform4fv(GetUniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::SetMat3(const std::string& name, const glm::mat3& value) const
{
    glUniformMatrix3fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
}

void Shader::SetMat4(const std::string& name, const glm::mat4& value) const
{
    // 행렬 유니폼 : glm은 열 우선(column-major)이라 transpose = GL_FALSE로 그대로 넘긴다
    glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
}
