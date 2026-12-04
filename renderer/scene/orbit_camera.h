#pragma once

#include <glm/glm.hpp>

// 궤도 카메라 : 기준점(target)을 중심으로 구면 위를 도는 카메라. 회전, 이동(pan), 줌 명령을 받음
class OrbitCamera
{
public:
    // 궤도 카메라 생성 : yaw 0도, pitch 0도이면 +Z 쪽에서 target을 바라봄(정면 = 환자 앞쪽 A면)
    explicit OrbitCamera(glm::vec3 startTarget = glm::vec3(0.0f), float startDistance = 3.5f,
                         float startYaw = 30.0f, float startPitch = 20.0f);

    // 회전 : 드래그한 픽셀만큼 yaw, pitch를 바꿈. 오른쪽으로 끌면 물체가 오른쪽으로 돌아가 보임
    void Rotate(float dxPixels, float dyPixels);

    // 이동(pan) : 커서 아래의 target 깊이 지점이 커서를 그대로 따라오도록 target을 옮김
    void Pan(float dxPixels, float dyPixels, float viewportHeightPixels);

    // 줌 : distance를 factor로 나눔. factor > 1이면 가까워짐
    void Zoom(float factor);

    // 초기화 : 생성할 때의 target, distance, yaw, pitch로 되돌림
    void Reset();

    // 뷰 행렬 : 카메라 위치에서 target을 바라보는 lookAt 행렬
    [[nodiscard]] glm::mat4 GetViewMatrix() const;
    // 카메라 위치 : target + distance X (구면 좌표 방향)
    [[nodiscard]] glm::vec3 GetPosition() const;

    [[nodiscard]] glm::vec3 GetTarget() const { return target; }
    [[nodiscard]] float GetDistance() const { return distance; }
    [[nodiscard]] float GetFov() const { return fov; }

private:
    glm::vec3 target;
    float distance;
    float yaw;
    float pitch;

    // 초기값 보관 : Reset()용
    glm::vec3 initialTarget;
    float initialDistance;
    float initialYaw;
    float initialPitch;

    float fov = 45.0f;
    float rotateSensitivity = 0.3f;

    static constexpr float MIN_DISTANCE = 0.5f;
    static constexpr float MAX_DISTANCE = 100.0f;
    static constexpr glm::vec3 WORLD_UP = glm::vec3(0.0f, 1.0f, 0.0f);
};
