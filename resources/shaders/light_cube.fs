// 버전 선언
#version 330 core

// 최종 출력
out vec4 FragColor;

// 램프 색 : 광원 위치를 보여 주는 작은 큐브. 조명 계산 없이 빛 색 그대로 칠함
uniform vec3 lightColor;

void main()
{
    FragColor = vec4(lightColor, 1.0);
}
