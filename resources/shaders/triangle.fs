#version 330 core

// 보간된 색 입력
in vec3 Color;

// 밝기 유니폼
uniform float brightness;

// 최종 출력
out vec4 FragColor;

void main()
{
    FragColor = vec4(Color * brightness, 1.0);
}
