#pragma once

#include <glm/glm.hpp>

class Shader;

// 광원 종류
enum class LightType
{
    POINT,          // 점광원 : 한 위치에서 모든 방향으로. 프래그먼트마다 빛 방향이 다름
    DIRECTIONAL     // 방향광 : 모든 프래그먼트에 같은 방향으로 들어오는 빛(아주 먼 광원)
};

// 광원 : Phong 조명
struct Light
{
    LightType Type = LightType::POINT;
    glm::vec3 Position = glm::vec3(0.0f);                   // 점광원 위치(월드 좌표)
    glm::vec3 Direction = glm::vec3(0.0f, 0.0f, -1.0f);     // 방향광이 나아가는 방향(월드 좌표, 단위 벡터)
    glm::vec3 Ambient = glm::vec3(0.15f);                   // 주변광 세기
    glm::vec3 Diffuse = glm::vec3(0.8f);                    // 난반사 세기
    glm::vec3 Specular = glm::vec3(1.0f);                   // 정반사 세기
};

// 재질 : 표면이 각 성분을 얼마나 반사하는지. 난반사 색은 텍스처(material.diffuse)에서 읽음
struct Material
{
    glm::vec3 Color = glm::vec3(1.0f);          // 텍스처 알파가 0인 곳의 바탕 난반사 색
    glm::vec3 Specular = glm::vec3(0.5f);       // 정반사 색(하이라이트 세기)
    float Shininess = 32.0f;                    // 광택 지수. 클수록 하이라이트가 작고 날카로움
};

// 셰이딩 모델 : 정반사 항을 반사 벡터(Phong)로 구할지 하프 벡터(Blinn-Phong)로 구할지
enum class ShadingModel
{
    PHONG,
    BLINN_PHONG
};

// 광원 유니폼 설정 : 셰이더의 Light 구조체 유니폼을 채움 (shader.Use() 후 호출)
void ApplyLight(const Shader& shader, const Light& light);

// 재질 유니폼 설정 : material을 채움 (diffuse 샘플러 유닛은 따로 설정)
void ApplyMaterial(const Shader& shader, const Material& material);

// 법선 행렬 : 모델 행렬의 왼쪽 위 3 * 3의 역행렬의 전치 (transpose(inverse(mat3(model))))
[[nodiscard]] glm::mat3 MakeNormalMatrix(const glm::mat4& model);
