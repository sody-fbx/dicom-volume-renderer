// 버전 선언
#version 330 core

// 정점 입력 : Mesh의 Vertex 구조체 배치
layout (location = 0) in vec3 aPos;             // 정점 위치(모델 좌표계)
layout (location = 1) in vec3 aNormal;          // 정점 법선(모델 좌표계, 단위 벡터)
layout (location = 2) in vec2 aTexCoords;       // 텍스처 좌표

// 단계 간 전달 : 위치와 법선을 월드 좌표로 넘김
out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;

// 변환 행렬
uniform mat4 model;             // 모델 좌표계 -> 월드 좌표계
uniform mat4 view;              // 월드 좌표계 -> 카메라 좌표계
uniform mat4 projection;        // 카메라 좌표계 -> 클립 좌표계
uniform mat3 normalMatrix;      // 법선 변환 행렬 = transpose(inverse(mat3(model))), CPU에서 계산

void main()
{
    // 월드 위치 : 프래그먼트 셰이더에서 광원 - 카메라까지의 방향을 구할 때 씀
    FragPos = vec3(model * vec4(aPos, 1.0));

    // 법선 변환 : 위치용 model이 아니라 법선 행렬로 변환
    Normal = normalMatrix * aNormal;

    TexCoords = aTexCoords;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
