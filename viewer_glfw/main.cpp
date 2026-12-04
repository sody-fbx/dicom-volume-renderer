#include "gl/debug_output.h"
#include "gl/screenshot.h"
#include "gl/shader.h"
#include "gl/texture.h"
#include "scene/camera.h"
#include "scene/orbit_camera.h"
#include "scene/projection.h"

#include <glad/gl.h>

// GLFW include : GLFW가 GL 헤더를 include X, GLAD가 GL 선언을 전부 제공
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>ㅇㅈ
#include <optional>
#include <string>
#include <vector>

// 최초 창 크기 설정
constexpr int SCR_WIDTH = 1280;
constexpr int SCR_HEIGHT = 720;

// 리소스 경로 : CMake가 넘긴 절대 경로
const std::filesystem::path RESOURCE_DIR = std::filesystem::path{ DVR_RESOURCE_DIR }.make_preferred();
const std::filesystem::path CAPTURE_DIR = std::filesystem::path{ DVR_CAPTURE_DIR }.make_preferred();

// 투영 범위와 격자 반복
constexpr float NEAR_PLANE = 0.1f;          // near 평면(월드 단위)
constexpr float FAR_PLANE = 100.0f;         // far 평면(월드 단위)
constexpr float FPS_ORTHO_FOCUS = 3.0f;     // FPS 모드에서 직교 투영 크기를 맞출 깊이
constexpr float GRID_REPEAT = 2.0f;         // 격자 한 변당 타일 수

// 카메라 모드
enum class CameraMode
{
	FPS,        // WASD + 마우스 시선
	ORBIT       // 드래그 회전·이동, 휠 줌
};

// 카메라 상태 : 두 카메라를 모두 만들어 두고 C키로 어느 쪽을 쓸지 고름
Camera camera;
OrbitCamera orbitCamera;
CameraMode cameraMode = CameraMode::ORBIT;
ProjectionMode projectionMode = ProjectionMode::PERSPECTIVE;

// 마우스 상태 : 직전 커서 위치. firstMouse는 첫 이벤트에서 큰 오프셋이 튀는 것을 막음
bool firstMouse = true;
double lastX = SCR_WIDTH / 2.0;
double lastY = SCR_HEIGHT / 2.0;

// 프레임 시간 : 이번 프레임과 지난 프레임 사이 시간(초)
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// 키 입력 상태 : key_callback이 바꾸고 렌더 루프가 읽는 값
bool screenshotRequested = false;
bool wireframe = false;
bool drawWithoutVAOTest = false;
float mixValue = 0.35f;

// 큐브 면 정의
struct CubeFace
{
    glm::vec3 Normal;       // 면 바깥쪽 법선
    glm::vec3 Right;        // 면을 밖에서 볼 때 오른쪽 축
    glm::vec3 Up;           // 면을 밖에서 볼 때 위쪽 축
    int AtlasColumn;        // 아틀라스에서 이 면이 들어 있는 칸의 열
    int AtlasRow;           // 아틀라스에서 이 면이 들어 있는 칸의 행
};

// 방향 큐브 면 : 화면 좌표(+X 오른쪽, +Y 위, +Z 화면 밖)에 환자 방향을 대응
const std::array CUBE_FACES{
    CubeFace{ { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 2, 0 },    // A (+Z)
    CubeFace{ { 0.0f, 0.0f, -1.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 0, 1 },  // P (-Z)
    CubeFace{ { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f }, 1, 0 },   // L (+X)
    CubeFace{ { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 0, 0 },   // R (-X)
    CubeFace{ { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, 1, 1 },   // S (+Y)
    CubeFace{ { 0.0f, -1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 2, 1 },   // I (-Y)
};

// 아틀라스 크기 : 3열 * 2행
constexpr float ATLAS_COLUMNS = 3.0f;
constexpr float ATLAS_ROWS = 2.0f;

// 큐브 정점 생성 : 면마다 삼각형 2개(정점 6개), 정점마다 위치 3 + 텍스처 좌표 2 + 아틀라스 좌표 2 = float 7개
std::vector<float> BuildCubeVertices()
{
    // 사각형 네 모서리 : (s, t)는 면 안의 0~1 좌표. 왼쪽 아래 -> 오른쪽 아래 -> 오른쪽 위 -> 왼쪽 위
    // 삼각형 순서 : (0, 1, 2), (0, 2, 3) — 둘 다 반시계
    const std::array<glm::vec2, 4> corners{ glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f),
                                            glm::vec2(0.0f, 1.0f) };
    const std::array<int, 6> order{ 0, 1, 2, 0, 2, 3 };

    std::vector<float> vertices;
    vertices.reserve(CUBE_FACES.size() * order.size() * 7);
    for (const CubeFace& face : CUBE_FACES)
    {
        for (int cornerIndex : order)
        {
            const glm::vec2 st = corners[cornerIndex];
            // 위치 : 면 중심(법선 * 0.5)에서 오른쪽/위쪽 축으로 +-0.5. 한 변이 1인 큐브
            const glm::vec3 position = face.Normal * 0.5f + face.Right * (st.x - 0.5f) + face.Up * (st.y - 0.5f);
            // 아틀라스 좌표 : 칸 위치 + 칸 안의 (s, t)를 전체 크기로 나눔
            const float atlasU = (static_cast<float>(face.AtlasColumn) + st.x) / ATLAS_COLUMNS;
            const float atlasV = ((ATLAS_ROWS - 1.0f - static_cast<float>(face.AtlasRow)) + st.y) / ATLAS_ROWS;
            vertices.insert(vertices.end(), { position.x, position.y, position.z, st.x, st.y, atlasU, atlasV });
        }
    }
    return vertices;
}

// 프레임버퍼 크기
struct FramebufferSize
{
	int Width;      // 픽셀 단위 너비
	int Height;     // 픽셀 단위 높이
};

// 프레임버퍼 크기 조회 : 출력 인자 두 개 대신 구조체 하나로 반환
FramebufferSize GetFramebufferSize(GLFWwindow* window)
{
    FramebufferSize size{ 0, 0 };
    glfwGetFramebufferSize(window, &size.Width, &size.Height);
    return size;
}

// 창 제목 갱신 : 현재 카메라 모드와 투영 방식을 제목줄에 표시
void UpdateWindowTitle(GLFWwindow* window)
{
    const std::string title = std::string("DicomVolumeRenderer - stage 01 | ") +
                              (cameraMode == CameraMode::ORBIT ? "Orbit" : "FPS") + " | " +
                              (projectionMode == ProjectionMode::PERSPECTIVE ? "Perspective" : "Orthographic");
    glfwSetWindowTitle(window, title.c_str());
}

// 카메라 모드 적용 : FPS는 커서를 숨기고 창에 가둠, 궤도는 커서를 보이게 함
void ApplyCameraMode(GLFWwindow* window)
{
    if (cameraMode == CameraMode::FPS)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        if (glfwRawMouseMotionSupported())
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }
    else
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    firstMouse = true;
    UpdateWindowTitle(window);
}

// 연속 입력 처리 : 매 프레임 키 상태를 확인 (누르고 있는 동안 계속 반응)
void ProcessInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // FPS 이동 : WASD를 카메라 이동 명령으로 바꿈
    if (cameraMode == CameraMode::FPS)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            camera.ProcessKeyboard(CameraMovement::RIGHT, deltaTime);
    }

    // 격자 섞기 비율 : 위/아래 화살표로 초당 0.5씩 바꿈
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
        mixValue = std::min(mixValue + 0.5f * deltaTime, 1.0f);
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
        mixValue = std::max(mixValue - 0.5f * deltaTime, 0.0f);
}

// 단발 입력 처리 : 키를 누른 순간에 한 번만 반응
void key_callback(GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
{
    if (action != GLFW_PRESS)
        return;

    switch (key)
    {
    case GLFW_KEY_F12: screenshotRequested = true; break;
    case GLFW_KEY_1: wireframe = !wireframe; break;
    case GLFW_KEY_F2: drawWithoutVAOTest = true; break;
    case GLFW_KEY_C:
        cameraMode = (cameraMode == CameraMode::ORBIT) ? CameraMode::FPS : CameraMode::ORBIT;
        ApplyCameraMode(window);
        break;
    case GLFW_KEY_P:
        projectionMode = (projectionMode == ProjectionMode::PERSPECTIVE) ? ProjectionMode::ORTHOGRAPHIC
                                                                         : ProjectionMode::PERSPECTIVE;
        UpdateWindowTitle(window);
        break;
    case GLFW_KEY_R:
        // 카메라 초기화 : 현재 모드의 카메라만 처음 상태로 되돌림
        if (cameraMode == CameraMode::ORBIT)
            orbitCamera.Reset();
        else
            camera = Camera();
        break;
    default: break;
    }
}

// 커서 이동 처리 : 직전 위치와의 차이를 현재 카메라 명령으로 바꿈
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    if (firstMouse)
    {
        lastX = xposIn;
        lastY = yposIn;
        firstMouse = false;
        return;
    }
    const float dx = static_cast<float>(xposIn - lastX);
    const float dy = static_cast<float>(yposIn - lastY);
    lastX = xposIn;
    lastY = yposIn;

    if (cameraMode == CameraMode::FPS)
    {
        // FPS 시선 : 위로 움직이면 위를 보도록 y 부호를 뒤집음(창 좌표 y는 아래로 증가)
        camera.ProcessMouseMovement(dx, -dy);
        return;
    }

    // 궤도 조작 : 왼쪽 버튼 드래그 = 회전, 오른쪽/가운데 버튼 드래그 = 이동(pan)
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        orbitCamera.Rotate(dx, dy);
    }
    else if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS ||
             glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS)
    {
        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(window, &windowWidth, &windowHeight);
        orbitCamera.Pan(dx, dy, static_cast<float>(windowHeight));
    }
}

// 휠 처리
void scroll_callback([[maybe_unused]] GLFWwindow* window, [[maybe_unused]] double xoffset, double yoffset)
{
    if (cameraMode == CameraMode::FPS)
        camera.ProcessMouseScroll(static_cast<float>(yoffset));     // 시야각
    else
		orbitCamera.Zoom(std::pow(1.1f, static_cast<float>(yoffset)));  // 거리(1칸에 1.1배)
}

// 뷰포트 갱신 : 프레임버퍼 크기가 바뀌면 뷰포트를 맞춤
void framebuffer_size_callback([[maybe_unused]] GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main()
{
    // GLFW 초기화와 컨텍스트 힌트 : OpenGL 3.3 Core Profile 컨텍스트를 요청
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // 깊이 버퍼 요청 : 기본 프레임버퍼에 24비트 깊이 버퍼를 붙임
    glfwWindowHint(GLFW_DEPTH_BITS, 24);

    // Debug Context 요청 : Debug 빌드에서만
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    // 창 생성 : 창과 GL Context를 만들고 현재 스레드의 컨텍스트로 지정
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "DicomVolumeRenderer - stage 01", nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window (OpenGL 3.3 Core)\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    ApplyCameraMode(window);

    // 수직 동기화 : SwapBuffers를 모니터 주사율에 고정. 0 : OFF, 1 : ON. (2 이상은 모니터가 지원하면 2프레임마다 교환)
    glfwSwapInterval(1);

    // GL 함수 로딩 : glad2로 GL 3.3 함수 포인터를 가져옴
    const int glVersion = gladLoadGL(glfwGetProcAddress);
    if (glVersion == 0)
    {
        std::cerr << "Failed to initialize GLAD\n";
        glfwTerminate();
        return -1;
    }
    std::cout << "GL_VENDOR   : " << glGetString(GL_VENDOR) << '\n'
              << "GL_RENDERER : " << glGetString(GL_RENDERER) << '\n'
              << "GL_VERSION  : " << glGetString(GL_VERSION) << '\n'
              << "GLSL        : " << glGetString(GL_SHADING_LANGUAGE_VERSION) << '\n';

    // Debug 출력 켜기 : Debug 컨텍스트이면 KHR_debug 콜백을 등록
    EnableDebugOutput();

    // 깊이 테스트 : 가까운 면이 먼 면을 가리도록 프래그먼트마다 깊이를 비교
    glEnable(GL_DEPTH_TEST);

    // 셰이더 로딩 : 실패하면 프로그램 종료
    std::optional<Shader> shader = Shader::Load(RESOURCE_DIR / "shaders" / "cube.vs",
                                                RESOURCE_DIR / "shaders" / "cube.fs");
    // 텍스처 로딩 : 아틀라스는 옆 칸을 읽지 않도록 CLAMP_TO_EDGE, 격자는 반복해서 깔도록 REPEAT
    std::optional<Texture> faceTexture = Texture::Load(RESOURCE_DIR / "textures" / "orientation_atlas.png",
                                                       GL_CLAMP_TO_EDGE);
    std::optional<Texture> gridTexture = Texture::Load(RESOURCE_DIR / "textures" / "grid.png", GL_REPEAT);
    if (!shader || !faceTexture || !gridTexture)
    {
        shader.reset();
        faceTexture.reset();
        gridTexture.reset();
        glfwTerminate();
        return -1;
    }

    // 샘플러 연결 : faceTexture는 0번 유닛, gridTexture는 1번 유닛에서 읽음
    faceTexture->Bind(0);
    gridTexture->Bind(1);
    shader->Use();
    shader->SetInt("faceTexture", 0);
    shader->SetInt("gridTexture", 1);
    shader->SetFloat("gridRepeat", GRID_REPEAT);

    // 정점 데이터 : 면 6개 * 정점 6개 = 36개
    const std::vector<float> vertices = BuildCubeVertices();
    const GLsizei vertexCount = static_cast<GLsizei>(vertices.size() / 7);

    // 큐브 배치 : 0번(원점)이 기본 궤도 카메라의 중심
    const std::array cubePositions{
        glm::vec3(0.0f, 0.0f, 0.0f),    glm::vec3(2.0f, 5.0f, -15.0f), glm::vec3(-1.5f, -2.2f, -2.5f),
        glm::vec3(-3.8f, -2.0f, -12.3f), glm::vec3(2.4f, -0.4f, -3.5f), glm::vec3(-1.7f, 3.0f, -7.5f),
        glm::vec3(1.3f, -2.0f, -2.5f),  glm::vec3(1.5f, 2.0f, -2.5f),  glm::vec3(1.5f, 0.2f, -1.5f),
        glm::vec3(-1.3f, 1.0f, -1.5f),
    };

    // VAO 생성 : VBO 바인딩과 정점 속성 3개를 VAO에 기록 (EBO 없이 glDrawArrays)
    GLuint VAO = 0;
    GLuint VBO = 0;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(),
                 GL_STATIC_DRAW);

    // 정점 속성 설정 : 0번 = 위치 3개, 1번 = 텍스처 좌표 2개, 2번 = 아틀라스 좌표 2개. 한 정점은 float 7개(stride)
    constexpr GLsizei stride = 7 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(5 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    std::cout << "Keys: C camera mode (orbit/FPS) | P projection | R reset current camera | Up/Down grid mix\n"
              << "      Orbit: LMB drag rotate, RMB/MMB drag pan, wheel zoom | FPS: WASD move, mouse to look around (cursor hidden), wheel fov\n"
              << "      F12 screenshot | 1 toggle wireframe | F2 draw-without-VAO test | ESC quit\n";

    // 렌더 루프 : 입력 - 그리기 - (스크린샷) - 버퍼 교환 - 이벤트 처리
    while (!glfwWindowShouldClose(window))
    {
        // 프레임 시간 계산 : ProcessInput의 이동 속도에 쓰임
        const float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // 최소화 처리 : 프레임버퍼 크기가 0이면 그리지 않고 이벤트를 기다림
        const auto [fbWidth, fbHeight] = GetFramebufferSize(window);
        if (fbWidth == 0 || fbHeight == 0)
        {
            glfwWaitEvents();
            continue;
        }

        ProcessInput(window);

        // 화면 지우기 : 색과 함께 깊이 버퍼도 매 프레임 지움
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 채우기 모드 : 1번 키로 와이어프레임을 켜고 끔
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

        // 뷰/투영 행렬 : 현재 카메라에서 뷰 행렬, 시야각, 직교 투영 크기를 맞출 깊이를 가져옴
        const bool orbit = (cameraMode == CameraMode::ORBIT);
        const glm::mat4 view = orbit ? orbitCamera.GetViewMatrix() : camera.GetViewMatrix();
        const float fov = orbit ? orbitCamera.GetFov() : camera.GetZoom();
        const float focusDistance = orbit ? orbitCamera.GetDistance() : FPS_ORTHO_FOCUS;
        const float aspect = static_cast<float>(fbWidth) / static_cast<float>(fbHeight);
        const glm::mat4 projection = MakeProjection(projectionMode, fov, aspect, focusDistance, NEAR_PLANE, FAR_PLANE);

        shader->Use();
        shader->SetMat4("view", view);
        shader->SetMat4("projection", projection);
        shader->SetFloat("mixValue", mixValue);

        // 텍스처 바인딩 : 유닛 0, 1에 각각 꽂음 (샘플러 유니폼에 넣은 번호와 짝)
        faceTexture->Bind(0);
        gridTexture->Bind(1);

        // 큐브 그리기 : 큐브마다 모델 행렬만 바꿔서 같은 VAO를 다시 그림
        glBindVertexArray(VAO);
        for (std::size_t i = 0; i < cubePositions.size(); ++i)
        {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), cubePositions[i]);
            const float angle = 20.0f * static_cast<float>(i);
            model = glm::rotate(model, glm::radians(angle), glm::vec3(1.0f, 0.3f, 0.5f));
            shader->SetMat4("model", model);
            glDrawArrays(GL_TRIANGLES, 0, vertexCount);
        }
        glBindVertexArray(0);

        // Debug 출력 테스트(임시, 오류 검출 확인용) : F2를 누르면 VAO 없이 한 번 그림
        if (drawWithoutVAOTest)
        {
            drawWithoutVAOTest = false;
            std::cout << "Issuing glDrawArrays with no VAO bound (expect GL_INVALID_OPERATION)...\n";
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // 스크린샷 : 버퍼를 교환하기 전에 back buffer를 읽어 산출물 저장
        if (screenshotRequested)
        {
            screenshotRequested = false;
            if (auto savedPath = SaveScreenshot(fbWidth, fbHeight, CAPTURE_DIR); savedPath)
                std::cout << "Screenshot saved: " << savedPath->string() << '\n';
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 정리 : GL 객체를 삭제 후 컨텍스트가 살아 있을 때 셰이더, 텍스처를 먼저 파괴
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    gridTexture.reset();
    faceTexture.reset();
    shader.reset();

    glfwTerminate();
    return 0;
}
