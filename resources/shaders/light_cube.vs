// 버전 선언
#version 330 core

// 정점 입력 : 램프는 위치만 씀 (법선, 텍스처 좌표 속성은 VAO에 있어도 읽지 않음)
layout (location = 0) in vec3 aPos;

// 변환 행렬
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
