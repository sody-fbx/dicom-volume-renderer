#include "scene/projection.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

glm::mat4 MakeProjection(ProjectionMode mode, float fovYDegrees, float aspect, float focusDistance, float nearPlane,
                         float farPlane)
{
    if (mode == ProjectionMode::PERSPECTIVE)
    {
        // 원근 투영 : 시야각, 종횡비, near, far로 절두체(frustum)를 정의
        return glm::perspective(glm::radians(fovYDegrees), aspect, nearPlane, farPlane);
    }

    // 직교 투영 : focusDistance 깊이의 원근 화면과 같은 크기의 상자(-w..w, -h..h, near..far)
    const float halfHeight = focusDistance * std::tan(glm::radians(fovYDegrees) * 0.5f);
    const float halfWidth = halfHeight * aspect;
    return glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, nearPlane, farPlane);
}
