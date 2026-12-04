#include "scene/camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

Camera::Camera(glm::vec3 startPosition, glm::vec3 startWorldUp, float startYaw, float startPitch)
    : position(startPosition), worldUp(startWorldUp), yaw(startYaw), pitch(startPitch)
{
    UpdateCameraVectors();
}

glm::mat4 Camera::GetViewMatrix() const
{
    // 뷰 행렬 : 카메라 위치에서 position + front 지점을 바라봄
    return glm::lookAt(position, position + front, up);
}

void Camera::ProcessKeyboard(CameraMovement direction, float deltaTime)
{
    // 프레임 독립 이동 : 속도 * 경과 시간
    const float velocity = movementSpeed * deltaTime;
    switch (direction)
    {
    case CameraMovement::FORWARD: position += front * velocity; break;
    case CameraMovement::BACKWARD: position -= front * velocity; break;
    case CameraMovement::LEFT: position -= right * velocity; break;
    case CameraMovement::RIGHT: position += right * velocity; break;
    }
}

void Camera::ProcessMouseMovement(float xoffset, float yoffset, bool constrainPitch)
{
    yaw += xoffset * mouseSensitivity;
    pitch += yoffset * mouseSensitivity;

    // pitch 제한 : 89도를 넘지 않게 자름
    if (constrainPitch)
        pitch = std::clamp(pitch, -89.0f, 89.0f);

    UpdateCameraVectors();
}

void Camera::ProcessMouseScroll(float yoffset)
{
    // 시야각 줌 : 휠을 올리면(yoffset > 0) 시야각이 좁아져 확대됨
    zoom = std::clamp(zoom - yoffset, 1.0f, 45.0f);
}

void Camera::UpdateCameraVectors()
{
    // 시선 방향 : 구면 좌표(yaw, pitch)를 직교 좌표 벡터로 바꿈
    glm::vec3 newFront;
    newFront.x = std::cos(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    newFront.y = std::sin(glm::radians(pitch));
    newFront.z = std::sin(glm::radians(yaw)) * std::cos(glm::radians(pitch));
    front = glm::normalize(newFront);

    // 오른쪽, 위쪽 축 : 외적으로 front에 수직인 두 축을 구함
    right = glm::normalize(glm::cross(front, worldUp));
    up = glm::normalize(glm::cross(right, front));
}
