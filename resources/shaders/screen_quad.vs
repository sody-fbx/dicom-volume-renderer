// 버전 선언
#version 330 core

// 정점 입력 : 화면 사각형. 법선(location 1)은 읽지 않음
layout (location = 0) in vec3 aPos;         // 정점 위치(NDC)
layout (location = 2) in vec2 aTexCoords;   // 텍스처 좌표

// 단계 간 전달 : FBO 텍스처를 읽을 좌표
out vec2 TexCoords;

void main()
{
    // 클립 좌표 : 정점이 이미 NDC(-1~1)이므로 행렬 없이 그대로 씀
    TexCoords = aTexCoords;
    gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
