# GLFW 뷰어 : 창·입력·UI만 담당하는 실행 파일
add_executable(DicomVolumeRenderer
    main.cpp
    dicom_tasks.h
    dicom_tasks.cpp
    viewer_state.h
    ui/dock_layout.h
    ui/dock_layout.cpp
    ui/settings_panel.h
    ui/settings_panel.cpp
    ui/slice_view_window.h
    ui/slice_view_window.cpp
    ui/view_canvas.h
    ui/view_canvas.cpp
    ui/view_window.h
    ui/view_window.cpp
)

# include 경로 : 뷰어 안의 헤더를 "ui/view_window.h"처럼 뷰어 폴더 기준으로 쓰게 한다
target_include_directories(DicomVolumeRenderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# 의존성 : 렌더러 코어 + GLFW + ImGui
target_link_libraries(DicomVolumeRenderer PRIVATE dvr_renderer glfw imgui::imgui dvr_compile_options)

# 리소스 경로 전달 : 리소스 폴더 절대 경로 매크로
target_compile_definitions(DicomVolumeRenderer PRIVATE
    DVR_RESOURCE_DIR="${PROJECT_SOURCE_DIR}/resources"
    DVR_CAPTURE_DIR="${PROJECT_SOURCE_DIR}/captures")
