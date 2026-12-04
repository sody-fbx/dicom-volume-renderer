// 버전 선언
#version 330 core

// 정점 입력
layout (location = 0) in vec3 aPos;             // 정점 위치(모델 좌표계)
layout (location = 1) in vec2 aTexCoords;       // 면마다 0~1인 텍스처 좌표(격자용)
layout (location = 2) in vec2 aAtlasCoords;     // 아틀라스 안의 텍스처 좌표(방향 글자용)

// 단계 간 전달 : 프래그먼트 셰이더에서 보간된 텍스처 좌표로 샘플링
out vec2 TexCoords;
out vec2 AtlasCoords;

// 변환 행렬
uniform mat4 model;         // 모델 변환 행렬(모델 좌표계 -> 월드 좌표계)
uniform mat4 view;          // 뷰 변환 행렬(월드 좌표계 -> 카메라 좌표계)
uniform mat4 projection;    // 투영 변환 행렬(카메라 좌표계 -> 클립 좌표계)

void main()
{
    TexCoords = aTexCoords;
    AtlasCoords = aAtlasCoords;
    // 정점 변환 : 오른쪽 행렬부터 적용된다(model -> view -> projection)
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
