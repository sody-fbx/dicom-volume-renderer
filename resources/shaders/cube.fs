// 버전 선언
#version 330 core

// 최종 출력
out vec4 FragColor;

// 단계 간 전달
in vec2 TexCoords;
in vec2 AtlasCoords;

// 텍스처
uniform sampler2D faceTexture;      // 아틀라스 텍스처(RGB)
uniform sampler2D gridTexture;      // 격자 텍스처(RGBA, 바탕 투명)

// 격자 섞기
uniform float mixValue;         // 0~1, 격자 섞기 정도
uniform float gridRepeat;       // 격자 반복 수

void main()
{
    // 텍스처 샘플링 : 격자 좌표는 1보다 커지므로 GL_REPEAT로 반복됨
    vec3 face = texture(faceTexture, AtlasCoords).rgb;
    vec4 grid = texture(gridTexture, TexCoords * gridRepeat);

    // 색 합성 : 격자의 알파가 있는 곳(선)에만 mixValue만큼 격자색을 섞음
    FragColor = vec4(mix(face, grid.rgb, grid.a * mixValue), 1.0);
}
