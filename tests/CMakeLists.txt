# 단위 테스트 : GL 컨텍스트 없이 도는 코어 로직(Window/Level, 좌표 변환, 단면 평면, 측정, 태그 파싱, DICOM 읽기)을 검사하는 GoogleTest 실행 파일
add_executable(dvr_tests
    dicom_loader_test.cpp
    dicom_tags_test.cpp
    dicom_test_series.h
    dicom_test_series.cpp
    measurement_test.cpp
    slice_plane_test.cpp
    volume_geometry_test.cpp
    window_level_test.cpp
)

target_include_directories(dvr_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# 의존성 : 렌더러 코어 + GoogleTest(main 포함) + ITK(합성 DICOM 파일 쓰기용)
target_link_libraries(dvr_tests PRIVATE dvr_renderer ${ITK_LIBRARIES} GTest::gtest_main dvr_compile_options)

# 테스트 등록 : 실행 파일 안의 TEST 목록을 읽어 ctest 테스트로 하나씩 등록
include(GoogleTest)
gtest_discover_tests(dvr_tests DISCOVERY_MODE PRE_TEST)
