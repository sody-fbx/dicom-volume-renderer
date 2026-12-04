#include "scene/orbit_camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

OrbitCamera::OrbitCamera(glm::vec3 startTarget, float startDistance, float startYaw, float startPitch)
    : target(startTarget), distance(startDistance), yaw(startYaw), pitch(startPitch),
      initialTarget(startTarget), initialDistance(startDistance), initialYaw(startYaw), initialPitch(startPitch)
{
}

void OrbitCamera::Rotate(float dxPixels, float dyPixels)
{
    // 회전 방향 : 오른쪽 드래그 -> 카메라가 왼쪽으로 돌아감(yaw 감소) -> 물체는 오른쪽으로 돈 것처럼 보임
    yaw -= dxPixels * rotateSensitivity;
    pitch = std::clamp(pitch + dyPixels * rotateSensitivity, -89.0f, 89.0f);
}

void OrbitCamera::Pan(float dxPixels, float dyPixels, float viewportHeightPixels)
{
    if (viewportHeightPixels <= 0.0f)
        return;

    // 픽셀당 월드 거리 : target 깊이에서 보이는 화면 높이 / 픽셀 수
    const float visibleHeight = 2.0f * distance * std::tan(glm::radians(fov) * 0.5f);
    const float worldPerPixel = visibleHeight / viewportHeightPixels;

    // 화면 축 : 카메라의 오른쪽, 위쪽 방향을 월드 좌표로 구함
    const glm::vec3 front = glm::normalize(target - GetPosition());
    const glm::vec3 right = glm::normalize(glm::cross(front, WORLD_UP));
    const glm::vec3 up = glm::cross(right, front);

    // target 이동 : 커서를 오른쪽으로 끌면 장면이 오른쪽으로 따라오도록 target(=시선 중심)은 왼쪽으로 감
    target += (-dxPixels * right + dyPixels * up) * worldPerPixel;
}

void OrbitCamera::Zoom(float factor)
{
    if (factor <= 0.0f)
        return;
    distance = std::clamp(distance / factor, MIN_DISTANCE, MAX_DISTANCE);
}

void OrbitCamera::Reset()
{
    target = initialTarget;
    distance = initialDistance;
    yaw = initialYaw;
    pitch = initialPitch;
}

glm::vec3 OrbitCamera::GetPosition() const
{
    // 구면 좌표 -> 위치 : yaw는 +Z축에서 +X 쪽으로 돈 각도, pitch는 XZ 평면에서 위로 든 각도
    const float yawRad = glm::radians(yaw);
    const float pitchRad = glm::radians(pitch);
    const glm::vec3 direction(std::cos(pitchRad) * std::sin(yawRad),
                              std::sin(pitchRad),
                              std::cos(pitchRad) * std::cos(yawRad));
    return target + distance * direction;
}

glm::mat4 OrbitCamera::GetViewMatrix() const
{
    return glm::lookAt(GetPosition(), target, WORLD_UP);
}
