# glad 라이브러리 : glad2로 생성한 GL 3.3 Core + KHR_debug 로더를 정적 라이브러리로 만든다
# 생성 명령 : python -m glad --api gl:core=3.3 --extensions GL_KHR_debug --out-path external/glad c
add_library(glad STATIC src/gl.c)
target_include_directories(glad SYSTEM PUBLIC include)
if(MSVC)
    target_compile_options(glad PRIVATE /utf-8)
endif()
