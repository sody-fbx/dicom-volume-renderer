# 최상위 빌드 설정 : 렌더러 코어, GLFW 뷰어, glad를 묶는 루트 CMake 파일
cmake_minimum_required(VERSION 3.25)

project(DicomVolumeRenderer
    VERSION 0.0.0
    DESCRIPTION "GPU volume rendering engine for DICOM, with GLFW and Qt viewers"
    LANGUAGES C CXX)

# C++ 표준 : C++17을 강제, 컴파일러 확장 OFF
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 서드파티 : vcpkg 매니페스트(vcpkg.json)로 설치된 라이브러리
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(Stb REQUIRED)
# Dear ImGui : GLFW 뷰어 전용 UI 라이브러리 (docking, GLFW·OpenGL3 백엔드 포함)
find_package(imgui CONFIG REQUIRED)
# ITK : DICOM 시리즈 읽기(GDCM 백엔드)에 필요한 모듈만 고름
find_package(ITK CONFIG REQUIRED COMPONENTS ITKCommon ITKIOImageBase ITKIOGDCM)
# GoogleTest : 단위 테스트 프레임워크 (tests/ 전용)
find_package(GTest CONFIG REQUIRED)

# 공통 컴파일 옵션 : 프로젝트 코드에만 적용할 경고 및 인코딩 옵션 묶음
add_library(dvr_compile_options INTERFACE)
if(MSVC)
    target_compile_options(dvr_compile_options INTERFACE /W4 /permissive- /utf-8 /Zc:__cplusplus)
    target_compile_definitions(dvr_compile_options INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(dvr_compile_options INTERFACE -Wall -Wextra -Wpedantic)
endif()

add_subdirectory(external/glad)
add_subdirectory(renderer)
add_subdirectory(viewer_glfw)

# 단위 테스트 : ctest가 dvr_tests의 테스트를 찾아 실행
enable_testing()
add_subdirectory(tests)
