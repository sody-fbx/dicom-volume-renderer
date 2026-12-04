#pragma once

#include <glm/glm.hpp>

// 투영 방식
enum class ProjectionMode
{
	PERSPECTIVE,        // 원근
	ORTHOGRAPHIC        // 직교
};

// 투영 행렬 생성 : 원근이면 glm::perspective, 직교이면 focusDistance 깊이에서 원근과 같은 크기로 보이는 glm::ortho
[[nodiscard]] glm::mat4 MakeProjection(ProjectionMode mode, float fovYDegrees, float aspect, float focusDistance,
                                       float nearPlane, float farPlane);
