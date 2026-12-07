#pragma once

#include <glad/gl.h>

#include <glm/glm.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

// 셰이더 프로그램 : 정점/프래그먼트 셰이더 파일을 컴파일, 링크하고 유니폼을 설정
class Shader
{
public:
    // 셰이더 로딩 : 두 파일을 읽어 프로그램을 만들고, 실패하면 std::nullopt를 반환
    [[nodiscard]] static std::optional<Shader> Load(const std::filesystem::path& vertexPath,
                                                    const std::filesystem::path& fragmentPath);

    ~Shader();

    // 복사 금지 : GL 프로그램 ID를 두 객체가 나눠 갖지 못함
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // 이동 허용 : ID의 소유권을 다른 객체로 넘기고 원래 객체는 0으로 비움
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    // 프로그램 사용 : 이후 draw 호출이 이 프로그램을 사용하도록 허용
    void Use() const;

    // 유니폼 설정 : 이름으로 유니폼 위치를 찾아 값을 넣음 (Use() 후에 호출)
    void SetBool(const std::string& name, bool value) const;
    void SetInt(const std::string& name, int value) const;
    void SetFloat(const std::string& name, float value) const;
    void SetVec2(const std::string& name, const glm::vec2& value) const;
    void SetVec3(const std::string& name, const glm::vec3& value) const;
    void SetVec4(const std::string& name, const glm::vec4& value) const;
    void SetMat3(const std::string& name, const glm::mat3& value) const;
    void SetMat4(const std::string& name, const glm::mat4& value) const;

    [[nodiscard]] GLuint GetID() const { return ID; }

private:
    // 내부 생성자 : 링크까지 성공한 프로그램 ID로만 객체를 만듬
    explicit Shader(GLuint programID);

    // 유니폼 위치 조회 : 위치를 캐시에서 찾고, 없으면 GL에 물어 저장
    GLint GetUniformLocation(const std::string& name) const;

    GLuint ID = 0;

    // 유니폼 위치 캐시 : <이름, 위치>. Set*()가 const라서 mutable로 둔다
    mutable std::unordered_map<std::string, GLint> uniformLocations;
};
