# 렌더러 코어 : OpenGL과 데이터 처리만 담당하는 정적 라이브러리
add_library(dvr_renderer STATIC
    gl/debug_output.h
    gl/debug_output.cpp
    gl/framebuffer.h
    gl/framebuffer.cpp
    gl/mesh.h
    gl/mesh.cpp
    gl/screenshot.h
    gl/screenshot.cpp
    gl/shader.h
    gl/shader.cpp
    gl/texture.h
    gl/texture.cpp
    scene/camera.h
    scene/camera.cpp
    scene/light.h
    scene/light.cpp
    scene/orbit_camera.h
    scene/orbit_camera.cpp
    scene/primitives.h
    scene/primitives.cpp
    scene/projection.h
    scene/projection.cpp
    scene/scene_renderer.h
    scene/scene_renderer.cpp
    scene/scene_settings.h
    scene/view.h
    scene/view.cpp
)

# include 경로 : 코어 헤더를 "gl/shader.h", "scene/camera.h"처럼 폴더 이름부터 쓰게 한다
target_include_directories(dvr_renderer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# 의존성 : glad와 glm은 공개 헤더에 나오므로 PUBLIC, stb는 구현 파일에서만 쓰므로 PRIVATE
target_include_directories(dvr_renderer SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(dvr_renderer
    PUBLIC glad glm::glm
    PRIVATE dvr_compile_options)
