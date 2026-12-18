// 버전 선언
#version 330 core

// 정점 입력 : 화면 사각형 메시(CreateScreenQuad)를 그대로 씀. 위치(location 0)는 읽지 않고 텍스처 좌표만 씀
layout (location = 2) in vec2 aTexCoords;   // 텍스처 좌표 (0~1)

// 단계 간 전달 : 볼륨 텍스처를 읽을 3D 좌표
out vec3 VolumeCoords;

// 유니폼 : 단면 평면(mm) -> 클립 좌표 변환, 단면의 실제 크기(mm)
uniform mat4 projection;
uniform vec2 planeSize;
// 유니폼 : 3D 텍스처 안에 놓인 단면 사각형 (왼쪽 위 모서리, 가로 벡터, 세로 벡터. 단위는 텍스처 좌표 0~1)
uniform vec3 sliceOrigin;
uniform vec3 sliceRight;
uniform vec3 sliceDown;

void main()
{
    // 단면 평면 좌표 : 텍스처 좌표 (0~1)에 단면 크기(mm)를 곱해 사각형을 mm 단위로 만듬
    vec2 planePos = aTexCoords * planeSize;
    gl_Position = projection * vec4(planePos, 0.0, 1.0);

    // 볼륨 좌표 : 왼쪽 위 모서리에서 가로로 s만큼, 세로로 t만큼 간 위치
    VolumeCoords = sliceOrigin + aTexCoords.x * sliceRight + aTexCoords.y * sliceDown;
}
