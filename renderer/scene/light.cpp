#include "scene/light.h"

#include "gl/shader.h"

void ApplyLight(const Shader& shader, const Light& light)
{
    // 광원 유니폼
    shader.SetBool("light.directional", light.Type == LightType::DIRECTIONAL);
    shader.SetVec3("light.position", light.Position);
    shader.SetVec3("light.direction", light.Direction);
    shader.SetVec3("light.ambient", light.Ambient);
    shader.SetVec3("light.diffuse", light.Diffuse);
    shader.SetVec3("light.specular", light.Specular);
}

void ApplyMaterial(const Shader& shader, const Material& material)
{
    shader.SetVec3("material.color", material.Color);
    shader.SetVec3("material.specular", material.Specular);
    shader.SetFloat("material.shininess", material.Shininess);
}

glm::mat3 MakeNormalMatrix(const glm::mat4& model)
{
    // 법선 행렬 계산 : 이동(4열)은 방향 벡터에 영향이 없으므로 3 * 3만 떼어 역전치
    return glm::transpose(glm::inverse(glm::mat3(model)));
}
