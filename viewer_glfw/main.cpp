#include "dicom_tasks.h"
#include "viewer_state.h"
#include "ui/dock_layout.h"
#include "ui/settings_panel.h"
#include "ui/slice_view_window.h"
#include "ui/view_window.h"

#include "gl/debug_output.h"
#include "gl/framebuffer.h"
#include "gl/screenshot.h"
#include "medical/slice_plane.h"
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

#include <array>
#include <cstddef>
#include <filesystem>
#include <iostream>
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

// 3D 뷰 카메라 시작 자세
constexpr float ORBIT_START_DISTANCE = 7.0f;        // 물체 세 개가 한 화면에 들어오는 거리
constexpr float ORBIT_START_YAW = 30.0f;            // 각도(수평 회전, 도)
constexpr float ORBIT_START_PITCH = 20.0f;          // 각도(수직 회전, 도)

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
    case GLFW_KEY_DELETE: viewerState.RemoveLastMeasurementRequested = true; break;
    default:
        // 도구 선택 : 1~6 키가 MouseTool의 순서와 같음
        if (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + MOUSE_TOOL_COUNT)
            viewerState.SliceTool = static_cast<MouseTool>(key - GLFW_KEY_1);
        break;
    }
}

// 3D 장면 뷰 생성
std::optional<View> CreateSceneView()
{
    const OrbitCamera camera(glm::vec3(0.0f), ORBIT_START_DISTANCE, ORBIT_START_YAW, ORBIT_START_PITCH);
    return View::Create("3D (perspective)", camera, ProjectionMode::PERSPECTIVE);
}

// 단면 뷰 목록 생성 : 축상, 관상, 시상 순서 (SLICE_AXES와 같은 순서)
std::optional<std::vector<SliceView>> CreateSliceViews()
{
    std::vector<SliceView> views;
    views.reserve(SLICE_AXES.size());
    for (const SliceAxis axis : SLICE_AXES)
    {
        std::optional<SliceView> view = SliceView::Create(axis);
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
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "DicomVolumeRenderer", nullptr, nullptr);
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

    // 렌더러 코어 생성
    std::optional<SceneRenderer> sceneRenderer = SceneRenderer::Create(RESOURCE_DIR);
    std::optional<View> sceneView = CreateSceneView();
    std::optional<SliceRenderer> sliceRenderer = SliceRenderer::Create(RESOURCE_DIR);
    std::optional<std::vector<SliceView>> sliceViews = CreateSliceViews();
    if (!sceneRenderer || !sceneView || !sliceRenderer || !sliceViews)
    {
        std::cerr << "Failed to create renderer resources\n";
        sceneRenderer.reset();
        sceneView.reset();
        sliceRenderer.reset();
        sliceViews.reset();
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwTerminate();
        return -1;
    }

    // 도킹 배치용 뷰 이름 : 왼쪽 위 3D, 오른쪽 위 관상, 왼쪽 아래 시상, 오른쪽 아래 축상
    const std::array<std::string, 4> dockCells{
        sceneView->GetName(),
        (*sliceViews)[AxisIndex(SliceAxis::CORONAL)].GetName(),
        (*sliceViews)[AxisIndex(SliceAxis::SAGITTAL)].GetName(),
        (*sliceViews)[AxisIndex(SliceAxis::AXIAL)].GetName(),
    };

    // DICOM 시리즈 찾기 예약 : 첫 프레임에 백그라운드에서 시작. 명령줄로 폴더를 줬으면 찾은 뒤 바로 읽음
    DicomTasks dicomTasks;
    viewerState.DicomRoot = argc > 1 ? std::filesystem::path(argv[1]) : DEFAULT_DICOM_DIR;
    viewerState.ScanRequested = true;
    dicomTasks.AutoLoadAfterScan = argc > 1;

    std::cout << "Slice: wheel/Up/Down/PgUp/PgDn slice | LMB tool | Shift+LMB crosshair | MMB pan | RMB drag or Ctrl+wheel zoom\n"
              << "Tools: 1 window/level | 2 crosshair | 3 distance | 4 HU point | 5 ellipse ROI | 6 rectangle ROI | Del remove last\n"
              << "3D   : LMB rotate | RMB/MMB pan | wheel zoom\n"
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
        UpdateDicomTasks(dicomTasks, viewerState, *sliceRenderer, *sliceViews);

        // UI 구성
        // 도킹 공간
        DrawDockSpace(dockCells, SETTINGS_WINDOW_NAME);
        // 단면 뷰 창 세 개
        std::vector<bool> sliceVisible(sliceViews->size(), false);
        for (std::size_t i = 0; i < sliceViews->size(); ++i)
        {
            const bool isActive = viewerState.ActiveKind == ViewKind::SLICE && viewerState.ActiveSliceView == i;
            bool clicked = false;
            sliceVisible[i] = DrawSliceViewWindow((*sliceViews)[i], *sliceRenderer, viewerState, isActive, clicked);
            if (clicked)
            {
                viewerState.ActiveKind = ViewKind::SLICE;
                viewerState.ActiveSliceView = i;
            }
        }
        // 3D 장면 뷰 창
        bool sceneClicked = false;
        const bool sceneVisible = DrawViewWindow(*sceneView, viewerState.ActiveKind == ViewKind::SCENE, sceneClicked);
        if (sceneClicked)
            viewerState.ActiveKind = ViewKind::SCENE;
        // 설정 패널
        DrawSettingsPanel(sceneRenderer->GetSettings(), *sceneView, *sliceRenderer, *sliceViews, viewerState);
        ImGui::Render();

        // 키 입력 반영 : 단면 이동(화살표, PageUp/PageDown), 마지막 측정 지우기(Delete), 활성 뷰 카메라 초기화(R키 또는 패널 버튼)
        SliceView& activeSliceView = (*sliceViews)[viewerState.ActiveSliceView];
        if (viewerState.SliceStepRequested != 0)
        {
            sliceRenderer->ScrollSlice(activeSliceView.GetAxis(), viewerState.SliceStepRequested);
            viewerState.SliceStepRequested = 0;
        }
        if (viewerState.RemoveLastMeasurementRequested)
        {
            viewerState.RemoveLastMeasurementRequested = false;
            sliceRenderer->GetMeasurements().RemoveLast();
        }
        const bool sceneActive = viewerState.ActiveKind == ViewKind::SCENE;
        if (viewerState.ResetViewRequested)
        {
            viewerState.ResetViewRequested = false;
            if (sceneActive)
                sceneView->ResetCamera();
            else
                activeSliceView.ResetCamera();
        }

        // 뷰 렌더링 : 설정을 반영(시간 진행, 십자선 범위, 텍스처 필터)하고, 보이는 뷰만 자기 FBO에 그림
        sceneRenderer->Update(deltaTime);
        sliceRenderer->Update();
        for (std::size_t i = 0; i < sliceViews->size(); ++i)
        {
            if (sliceVisible[i])
                sliceRenderer->Render((*sliceViews)[i]);
        }
        if (sceneVisible)
            sceneRenderer->Render(*sceneView);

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
            const std::optional<std::filesystem::path> savedPath =
                sceneActive ? sceneView->SaveScreenshot(CAPTURE_DIR) : activeSliceView.SaveScreenshot(CAPTURE_DIR);
            const std::string& viewName = sceneActive ? sceneView->GetName() : activeSliceView.GetName();
            if (savedPath)
                std::cout << "View screenshot saved (" << viewName << "): " << savedPath->string() << '\n';
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 정리 : 컨텍스트가 살아 있을 때 뷰(FBO)와 렌더러(셰이더, 텍스처, 메시), ImGui의 GL 객체를 먼저 파괴
    sliceViews.reset();
    sliceRenderer.reset();
    sceneView.reset();
    sceneRenderer.reset();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwTerminate();
    return 0;
}
