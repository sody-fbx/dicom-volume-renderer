// 버전 선언
#version 330 core

// 정점 입력
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;

// 단계 간 전달
out vec3 Color;

void main()
{
    Color = aColor;
    gl_Position = vec4(aPos, 1.0);
}
