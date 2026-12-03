#include "gl/debug_output.h"
#include "gl/screenshot.h"
#include "gl/shader.h"

#include <glad/gl.h>

// GLFW include : GLFW가 GL 헤더를 include X, GLAD가 GL 선언을 전부 제공
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>

// 최초 창 크기 설정
constexpr int SCR_WIDTH = 1280;
constexpr int SCR_HEIGHT = 720;

// 리소스 경로 : CMake가 넘긴 절대 경로
const std::filesystem::path RESOURCE_DIR = std::filesystem::path{ DVR_RESOURCE_DIR }.make_preferred();
const std::filesystem::path CAPTURE_DIR = std::filesystem::path{ DVR_CAPTURE_DIR }.make_preferred();

// 키 입력 상태 : key_callback이 바꾸고 렌더 루프가 읽는 플래그
bool screenshotRequested = false;
bool wireframe = false;
bool drawWithoutVAOTest = false;

// 연속 입력 처리 : 매 프레임 키 상태를 확인 (누르고 있는 동안 계속 반응)
void ProcessInput(GLFWwindow* window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
}

// 단발 입력 처리 : 키를 누른 순간에 한 번만 반응
void key_callback([[maybe_unused]] GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
{
    if (action != GLFW_PRESS)
        return;

    switch (key)
    {
    case GLFW_KEY_F12: screenshotRequested = true; break;
    case GLFW_KEY_1: wireframe = !wireframe; break;
    case GLFW_KEY_F2: drawWithoutVAOTest = true; break;
    default: break;
    }
}

// 프레임버퍼 크기가 바뀌면 창 크기 변경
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

    // Debug Context 요청 : Debug 빌드에서만
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    // 창 생성 : 창과 GL Context를 만들고 현재 스레드의 컨텍스트로 지정
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "DicomVolumeRenderer - stage 00", nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window (OpenGL 3.3 Core)\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetKeyCallback(window, key_callback);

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

	// Debug 출력 ON
    EnableDebugOutput();

    // 셰이더 로딩 : 실패하면 프로그램 종료
    std::optional<Shader> shader = Shader::Load(RESOURCE_DIR / "shaders" / "triangle.vs",
                                                RESOURCE_DIR / "shaders" / "triangle.fs");
    if (!shader)
    {
        glfwTerminate();
        return -1;
    }

    // 정점 데이터 : 사각형 네 꼭짓점(interleaved)
    // clang-format off
    const float vertices[] = {
        // 위치               // 색
         0.5f,  0.5f, 0.0f,   1.0f, 0.3f, 0.3f,   // 오른쪽 위
         0.5f, -0.5f, 0.0f,   0.3f, 1.0f, 0.3f,   // 오른쪽 아래
        -0.5f, -0.5f, 0.0f,   0.3f, 0.3f, 1.0f,   // 왼쪽 아래
        -0.5f,  0.5f, 0.0f,   1.0f, 1.0f, 0.3f,   // 왼쪽 위
    };
    // 인덱스 데이터 : 꼭짓점 4개를 재사용해 삼각형 2개
    const unsigned int indices[] = {
        0, 1, 3,   // 첫 번째 삼각형
        1, 2, 3,   // 두 번째 삼각형
    };
    // clang-format on

	// VAO 생성 : VBO와 EBO 바인딩, 정점 속성 설정을 VAO에 기록
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);
    glBindVertexArray(VAO);

    // VBO 업로드 : 정점 데이터를 GPU 버퍼로 복사
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // EBO 업로드 : 인덱스 데이터를 GPU 버퍼로 복사
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // 정점 속성 설정 : 0번 = 위치 3개, 1번 = 색 3개. 한 정점은 float 6개(stride)
    constexpr GLsizei stride = 6 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // 바인딩 해제 : VAO 해제 후 VBO를 해제
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    std::cout << "Keys: F12 screenshot | 1 toggle wireframe | F2 draw-without-VAO test | ESC quit\n";

    // 렌더 루프 : 입력 - 그리기 - (스크린샷) - 버퍼 교환 - 이벤트 처리
    while (!glfwWindowShouldClose(window))
    {
        ProcessInput(window);

        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // 채우기 모드 : 1번 키로 와이어프레임을 켜고 끔
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

        // 사각형 그리기 : 셰이더와 VAO를 바인딩, 인덱스 6개로 삼각형 2개를 Draw
        shader->Use();
        const float time = static_cast<float>(glfwGetTime());
        shader->SetFloat("brightness", 0.65f + 0.35f * std::sin(time * 2.0f));
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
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
            int fbWidth = 0;
            int fbHeight = 0;
            glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
            if (auto savedPath = SaveScreenshot(fbWidth, fbHeight, CAPTURE_DIR); savedPath)
                std::cout << "Screenshot saved: " << savedPath->string() << '\n';
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 정리 : GL 객체를 삭제 후 컨텍스트가 살아 있을 때 셰이더를 먼저 파괴
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    shader.reset();

    glfwTerminate();
    return 0;
}
