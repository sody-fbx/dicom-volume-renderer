// 버전 선언
#version 330 core

// 정점 입력 : 화면 사각형 메시(CreateScreenQuad)를 그대로 씀. 위치(location 0)는 읽지 않고 텍스처 좌표만 씀
layout (location = 2) in vec2 aTexCoords;   // 텍스처 좌표 (0~1)

// 단계 간 전달 : 단면 텍스처를 읽을 좌표
out vec2 TexCoords;

// 유니폼 : 단면 평면(mm) -> 클립 좌표 변환, 단면의 실제 크기(mm)
uniform mat4 projection;
uniform vec2 planeSize;
// 유니폼 : 뒤집을 축 (x = 좌우, y = 상하. 0 = 그대로, 1 = 뒤집음)
uniform vec2 flip;

void main()
{
    // 단면 평면 좌표 : 텍스처 좌표 (0~1)에 단면 크기(mm)를 곱해 사각형을 mm 단위로 만듬
    vec2 planePos = aTexCoords * planeSize;
    gl_Position = projection * vec4(planePos, 0.0, 1.0);

    // 텍스처 좌표 : 뒤집을 축은 t 대신 1 - t를 읽어 영상만 뒤집음
    TexCoords = mix(aTexCoords, 1.0 - aTexCoords, flip);
}
