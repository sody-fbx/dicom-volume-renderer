# GLFW 뷰어 : 창·입력·UI만 담당하는 실행 파일
add_executable(DicomVolumeRenderer main.cpp)

target_link_libraries(DicomVolumeRenderer PRIVATE dvr_renderer glfw dvr_compile_options)

# 리소스 경로 전달 : 리소스 폴더 절대 경로 매크로
target_compile_definitions(DicomVolumeRenderer PRIVATE
    DVR_RESOURCE_DIR="${PROJECT_SOURCE_DIR}/resources"
    DVR_CAPTURE_DIR="${PROJECT_SOURCE_DIR}/captures")
