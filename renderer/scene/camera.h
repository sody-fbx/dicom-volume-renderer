#pragma once

#include <glm/glm.hpp>

// 카메라 이동 방향 : 키보드 입력을 창 시스템과 무관한 방향 값으로 전달
enum class CameraMovement
{
    FORWARD,
    BACKWARD,
    LEFT,
    RIGHT
};

// 카메라 기본값
inline constexpr float YAW = -90.0f;
inline constexpr float PITCH = 0.0f;
inline constexpr float SPEED = 2.5f;            // 이동 속도(단위/초)
inline constexpr float SENSITIVITY = 0.1f;      // 마우스 감도(도/픽셀)
inline constexpr float ZOOM = 45.0f;            // 시야각(도)

// FPS 카메라 : 위치와 yaw, pitch(오일러 각)로 시선을 정하고, WASD와 마우스로 움직이는 1인칭 카메라
class Camera
{
public:
    explicit Camera(glm::vec3 startPosition = glm::vec3(0.0f, 0.0f, 3.0f),
                    glm::vec3 startWorldUp = glm::vec3(0.0f, 1.0f, 0.0f),
                    float startYaw = YAW, float startPitch = PITCH);

    // 뷰 행렬 : 월드 좌표를 카메라 좌표로 바꾸는 행렬(glm::lookAt)
    [[nodiscard]] glm::mat4 GetViewMatrix() const;

    // 키보드 이동 : 방향과 프레임 시간(초)만큼 위치를 옮김
    void ProcessKeyboard(CameraMovement direction, float deltaTime);

    // 마우스 시선 회전 : 픽셀 오프셋에 감도를 곱해 yaw, pitch를 바꿈
    void ProcessMouseMovement(float xoffset, float yoffset, bool constrainPitch = true);

    // 스크롤 줌 : 시야각(fov)을 1도~45도 사이에서 바꿈
    void ProcessMouseScroll(float yoffset);

    [[nodiscard]] glm::vec3 GetPosition() const { return position; }
    [[nodiscard]] glm::vec3 GetFront() const { return front; }
    [[nodiscard]] float GetZoom() const { return zoom; }

private:
    // 방향 벡터 갱신 : yaw, pitch로 front를 다시 계산하고, 외적으로 right, up을 구함
    void UpdateCameraVectors();

    glm::vec3 position;
    glm::vec3 front = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 right = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 worldUp;

    float yaw;
    float pitch;

    float movementSpeed = SPEED;
    float mouseSensitivity = SENSITIVITY;
    float zoom = ZOOM;
};
