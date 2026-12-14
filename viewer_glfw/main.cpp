#include "dicom_tasks.h"
#include "viewer_state.h"
#include "ui/dock_layout.h"
#include "ui/settings_panel.h"
#include "ui/slice_view_window.h"
#include "ui/view_window.h"

#include "gl/debug_output.h"
#include "gl/framebuffer.h"
#include "gl/screenshot.h"
#include "medical/slice_renderer.h"
#include "medical/slice_view.h"
#include "scene/orbit_camera.h"
#include "scene/projection.h"
#include "scene/scene_renderer.h"
#include "scene/view.h"

#include <glad/gl.h>

// GLFW include : GLFW가 GL 헤더를 include X, GLAD가 GL 선언을 전부 제공
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>

// Dear ImGui : 코어 UI 라이브러리와 GLFW(입력), OpenGL3(그리기) 백엔드
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

// 최초 창 크기 설정
constexpr int SCR_WIDTH = 1600;
constexpr int SCR_HEIGHT = 900;

// 리소스 경로 : CMake가 넘긴 절대 경로
const std::filesystem::path RESOURCE_DIR = std::filesystem::path{ DVR_RESOURCE_DIR }.make_preferred();
const std::filesystem::path CAPTURE_DIR = std::filesystem::path{ DVR_CAPTURE_DIR }.make_preferred();
// 기본 DICOM 폴더 : 명령줄 인수가 없으면 여기서 시리즈를 찾음 (의료 데이터라 커밋하지 않음, README에 받는 방법)
const std::filesystem::path DEFAULT_DICOM_DIR = RESOURCE_DIR / "dicom";

// 카메라 시작 거리 : 물체 세 개(x = -2.2, 0, 2.2)가 한 화면에 들어오는 거리
constexpr float ORBIT_START_DISTANCE = 7.0f;

// 설정 패널 창 이름 : 도킹 배치와 settings_panel.cpp의 ImGui::Begin이 같은 이름을 써야 함
constexpr const char* SETTINGS_WINDOW_NAME = "Settings";

// 뷰어 상태 : key_callback이 바꾸고 렌더 루프가 읽는 값
ViewerState viewerState;

// 단발 입력 처리 : 키를 누른 순간에 한 번만 반응 (단면 이동 키는 누르고 있으면 반복)
void key_callback(GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, int mods)
{
    if (action == GLFW_RELEASE || ImGui::GetIO().WantCaptureKeyboard)
        return;

    // 단면 이동 키 : 누르고 있는 동안 GLFW_REPEAT가 계속 오므로 반복 이동
    switch (key)
    {
    case GLFW_KEY_UP: viewerState.SliceStepRequested -= 1; return;
    case GLFW_KEY_DOWN: viewerState.SliceStepRequested += 1; return;
    case GLFW_KEY_PAGE_UP: viewerState.SliceStepRequested -= 10; return;
    case GLFW_KEY_PAGE_DOWN: viewerState.SliceStepRequested += 10; return;
    default: break;
    }
    if (action != GLFW_PRESS)
        return;

    switch (key)
    {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;
    case GLFW_KEY_F12:
        // 스크린샷 : F12는 창 전체(UI 포함), Shift+F12는 활성 뷰의 FBO만
        if (mods & GLFW_MOD_SHIFT)
            viewerState.ViewScreenshotRequested = true;
        else
            viewerState.WindowScreenshotRequested = true;
        break;
    case GLFW_KEY_R: viewerState.ResetViewRequested = true; break;
    case GLFW_KEY_F2: viewerState.DrawWithoutVAOTest = true; break;
    default: break;
    }
}

// 장면 뷰 목록 생성 : 조명 테스트 장면을 보는 원근 3D 뷰 하나와 방향이 고정된 직교 뷰 두 개
std::optional<std::vector<View>> CreateSceneViews()
{
    struct ViewSpec
    {
        const char* Name;
        float Yaw;
        float Pitch;
        ProjectionMode Projection;
        bool RotationEnabled;
    };
    const ViewSpec specs[] = {
        { "3D (perspective)", 30.0f, 20.0f, ProjectionMode::PERSPECTIVE, true },
        { "Front (+Z, ortho)", 0.0f, 0.0f, ProjectionMode::ORTHOGRAPHIC, false },
        { "Right (+X, ortho)", 90.0f, 0.0f, ProjectionMode::ORTHOGRAPHIC, false },
    };

    std::vector<View> views;
    views.reserve(std::size(specs));
    for (const ViewSpec& spec : specs)
    {
        const OrbitCamera camera(glm::vec3(0.0f), ORBIT_START_DISTANCE, spec.Yaw, spec.Pitch);
        std::optional<View> view = View::Create(spec.Name, camera, spec.Projection, spec.RotationEnabled);
        if (!view)
            return std::nullopt;
        views.push_back(std::move(*view));
    }
    return views;
}

// 명령줄 : DicomVolumeRenderer [DICOM 폴더]
int main(int argc, char* argv[])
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

    // 기본 프레임버퍼 깊이 버퍼 끄기 : 창에는 ImGui(2D)만 그림
    glfwWindowHint(GLFW_DEPTH_BITS, 0);

    // Debug Context 요청 : Debug 빌드에서만
#ifndef NDEBUG
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    // 창 생성 : 창과 GL Context를 만들고 현재 스레드의 컨텍스트로 지정
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "DicomVolumeRenderer - stage 04", nullptr, nullptr);
    if (window == nullptr)
    {
        std::cerr << "Failed to create GLFW window (OpenGL 3.3 Core)\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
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

    // Debug 출력 켜기 : Debug 컨텍스트이면 KHR_debug 콜백을 등록
    EnableDebugOutput();

    // ImGui 초기화 : 컨텍스트 생성, 도킹 켜기, 백엔드 연결
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();
    float contentScaleX = 1.0f;
    float contentScaleY = 1.0f;
    glfwGetWindowContentScale(window, &contentScaleX, &contentScaleY);
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(contentScaleX);
    style.FontScaleDpi = contentScaleX;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // 렌더러 코어 생성 : 장면 렌더러와 장면 뷰 세 개, 단면 렌더러와 축상 단면 뷰
    std::optional<SceneRenderer> sceneRenderer = SceneRenderer::Create(RESOURCE_DIR);
    std::optional<std::vector<View>> sceneViews = CreateSceneViews();
    std::optional<SliceRenderer> sliceRenderer = SliceRenderer::Create(RESOURCE_DIR);
    std::optional<SliceView> sliceView = SliceView::Create("Axial");
    if (!sceneRenderer || !sceneViews || !sliceRenderer || !sliceView)
    {
        std::cerr << "Failed to create renderer resources\n";
        sceneRenderer.reset();
        sceneViews.reset();
        sliceRenderer.reset();
        sliceView.reset();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwTerminate();
        return -1;
    }

    // 도킹 배치용 뷰 이름 목록 : 2 * 2 순서(원근 3D, 정면, 오른쪽, 축상 단면)
    std::vector<std::string> viewNames;
    for (const View& view : *sceneViews)
        viewNames.push_back(view.GetName());
    viewNames.push_back(sliceView->GetName());

    // DICOM 시리즈 찾기 예약 : 첫 프레임에 백그라운드에서 시작. 명령줄로 폴더를 줬으면 찾은 뒤 바로 읽음
    DicomTasks dicomTasks;
    viewerState.DicomRoot = argc > 1 ? std::filesystem::path(argv[1]) : DEFAULT_DICOM_DIR;
    viewerState.ScanRequested = true;
    dicomTasks.AutoLoadAfterScan = argc > 1;

    std::cout << "Axial: wheel/Up/Down/PgUp/PgDn slice | LMB drag window/level | MMB pan | RMB drag or Ctrl+wheel zoom\n"
              << "3D   : LMB rotate (perspective view) | RMB/MMB pan | wheel zoom\n"
              << "Keys : R reset active view | F12 save window | Shift+F12 save active view | F2 no-VAO test | ESC quit\n";

    // 프레임 시간 : 이번 프레임과 지난 프레임 사이 시간(초)
    float lastFrame = 0.0f;

    // 렌더 루프 : UI 구성 - 뷰마다 FBO에 그리기 - 창에 UI 그리기 - (스크린샷) - 버퍼 교환 - 이벤트 처리
    while (!glfwWindowShouldClose(window))
    {
        // 프레임 시간 계산 : 점광원 궤도에 쓰임
        const float currentFrame = static_cast<float>(glfwGetTime());
        const float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // 최소화 처리 : 프레임버퍼 크기가 0이면 그리지 않고 이벤트를 기다림
        int fbWidth = 0;
        int fbHeight = 0;
        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
        if (fbWidth == 0 || fbHeight == 0)
        {
            glfwWaitEvents();
            continue;
        }

        // ImGui 프레임 시작 : 백엔드가 입력/창 크기를 ImGui에 넣고 새 프레임을 엶
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // DICOM 작업 : 찾기/읽기 요청을 시작하고, 끝난 결과(새 볼륨)를 단면 렌더러에 넘김
        UpdateDicomTasks(dicomTasks, viewerState, *sliceRenderer, *sliceView);

        // UI 구성
        // 도킹 공간
        DrawDockSpace(viewNames, SETTINGS_WINDOW_NAME);
        // 장면 뷰 창 세 개
        std::vector<bool> sceneVisible(sceneViews->size(), false);
        for (std::size_t i = 0; i < sceneViews->size(); ++i)
        {
            const bool isActive = viewerState.ActiveKind == ViewKind::SCENE &&
                                  viewerState.ActiveSceneView == static_cast<int>(i);
            bool clicked = false;
            sceneVisible[i] = DrawViewWindow((*sceneViews)[i], isActive, clicked);
            if (clicked)
            {
                viewerState.ActiveKind = ViewKind::SCENE;
                viewerState.ActiveSceneView = static_cast<int>(i);
            }
        }
        // 축상 단면 뷰 창
        bool sliceClicked = false;
        const bool sliceVisible = DrawSliceViewWindow(*sliceView, *sliceRenderer,
                                                      viewerState.ActiveKind == ViewKind::SLICE, sliceClicked);
        if (sliceClicked)
            viewerState.ActiveKind = ViewKind::SLICE;
        // 설정 패널
        DrawSettingsPanel(sceneRenderer->GetSettings(), *sceneViews, *sliceRenderer, *sliceView, viewerState);
        ImGui::Render();

        // 키 입력 반영 : 단면 이동(화살표, PageUp/PageDown), 활성 뷰 카메라 초기화(R키 또는 패널 버튼)
        if (viewerState.SliceStepRequested != 0)
        {
            sliceRenderer->ScrollSlice(viewerState.SliceStepRequested);
            viewerState.SliceStepRequested = 0;
        }
        View* activeSceneView = viewerState.ActiveKind == ViewKind::SCENE
                                    ? &(*sceneViews)[static_cast<std::size_t>(viewerState.ActiveSceneView)]
                                    : nullptr;
        if (viewerState.ResetViewRequested)
        {
            viewerState.ResetViewRequested = false;
            if (activeSceneView != nullptr)
                activeSceneView->ResetCamera();
            else
                sliceView->ResetCamera();
        }

        // 뷰 렌더링 : 설정을 반영(시간 진행, 단면 텍스처 갱신)하고, 보이는 뷰만 자기 FBO에 그림
        sceneRenderer->Update(deltaTime);
        sliceRenderer->Update();
        if (sliceVisible)
            sliceRenderer->Render(*sliceView);
        for (std::size_t i = 0; i < sceneViews->size(); ++i)
        {
            if (sceneVisible[i])
                sceneRenderer->Render((*sceneViews)[i]);
        }

        // Debug 출력 테스트(임시, 오류 검출 확인용) : F2를 누르면 VAO 없이 한 번 그림
        if (viewerState.DrawWithoutVAOTest)
        {
            viewerState.DrawWithoutVAOTest = false;
            std::cout << "Issuing glDrawArrays with no VAO bound (expect GL_INVALID_OPERATION)...\n";
            glBindVertexArray(0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // 창 그리기 : 기본 프레임버퍼를 지우고 ImGui(뷰 이미지 + 패널)를 그림
        Framebuffer::BindDefault();
        glViewport(0, 0, fbWidth, fbHeight);
        glClearColor(0.06f, 0.06f, 0.07f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // 스크린샷 : 창 전체는 버퍼 교환 전에 back buffer를, 뷰는 그 뷰의 FBO를 읽음
        if (viewerState.WindowScreenshotRequested)
        {
            viewerState.WindowScreenshotRequested = false;
            if (auto savedPath = SaveScreenshot(fbWidth, fbHeight, CAPTURE_DIR); savedPath)
                std::cout << "Window screenshot saved: " << savedPath->string() << '\n';
        }
        if (viewerState.ViewScreenshotRequested)
        {
            viewerState.ViewScreenshotRequested = false;
            const std::optional<std::filesystem::path> savedPath = activeSceneView != nullptr
                                                                       ? activeSceneView->SaveScreenshot(CAPTURE_DIR)
                                                                       : sliceView->SaveScreenshot(CAPTURE_DIR);
            const std::string& viewName = activeSceneView != nullptr ? activeSceneView->GetName() : sliceView->GetName();
            if (savedPath)
                std::cout << "View screenshot saved (" << viewName << "): " << savedPath->string() << '\n';
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 정리 : 컨텍스트가 살아 있을 때 뷰(FBO)와 렌더러(셰이더, 텍스처, 메시), ImGui의 GL 객체를 먼저 파괴
    sliceView.reset();
    sliceRenderer.reset();
    sceneViews.reset();
    sceneRenderer.reset();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwTerminate();
    return 0;
}
