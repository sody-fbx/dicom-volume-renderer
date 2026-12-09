// 버전 선언
#version 330 core

// 최종 출력
out vec4 FragColor;

// 단계 간 전달 : 화면 사각형의 텍스처 좌표
in vec2 TexCoords;

// 장면 텍스처 : 장면을 그린 FBO의 색 첨부
uniform sampler2D screenTexture;
// 효과 번호 : C++의 PostEffect 값과 같은 순서 (0 없음, 1 반전, 2 흑백, 3 선명, 4 흐림, 5 경계)
uniform int effect;

// 3 * 3 커널 적용 : 주변 9픽셀에 가중치를 곱해 더함
vec3 ApplyKernel(float kernel[9])
{
    vec2 texelSize = 1.0 / vec2(textureSize(screenTexture, 0));
    vec3 result = vec3(0.0);
    for (int i = 0; i < 9; ++i)
    {
        // 이웃 위치 : i를 (열, 행) = (-1~1, -1~1)로 바꿈. 행은 위(+1)부터 시작해 커널 배열의 읽는 순서와 맞춤
        vec2 offset = vec2(float(i % 3 - 1), float(1 - i / 3)) * texelSize;
        result += texture(screenTexture, TexCoords + offset).rgb * kernel[i];
    }
    return result;
}

void main()
{
    vec3 color = texture(screenTexture, TexCoords).rgb;

    if (effect == 1)
    {
        // 반전 : 1에서 뺌
        color = 1.0 - color;
    }
    else if (effect == 2)
    {
        // 흑백 : 사람 눈이 초록에 가장 민감한 것을 반영한 가중 평균(Rec. 709 휘도 계수)
        float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
        color = vec3(luminance);
    }
    else if (effect == 3)
    {
        // 선명 : 가운데를 강하게, 이웃을 빼서 경계를 강조. 가중치 합이 1이라 전체 밝기는 유지
        float kernel[9] = float[](-1.0, -1.0, -1.0,
                                  -1.0,  9.0, -1.0,
                                  -1.0, -1.0, -1.0);
        color = ApplyKernel(kernel);
    }
    else if (effect == 4)
    {
        // 흐림 : 가운데 4, 상하좌우 2, 대각 1의 가우시안 근사. 합 16으로 나눠 밝기 유지
        float kernel[9] = float[](1.0 / 16.0, 2.0 / 16.0, 1.0 / 16.0,
                                  2.0 / 16.0, 4.0 / 16.0, 2.0 / 16.0,
                                  1.0 / 16.0, 2.0 / 16.0, 1.0 / 16.0);
        color = ApplyKernel(kernel);
    }
    else if (effect == 5)
    {
        // 경계 검출 : 가중치 합이 0이라 밝기가 고른 곳은 검게, 값이 급히 바뀌는 곳만 밝게 남음
        float kernel[9] = float[](1.0,  1.0, 1.0,
                                  1.0, -8.0, 1.0,
                                  1.0,  1.0, 1.0);
        color = ApplyKernel(kernel);
    }

    FragColor = vec4(color, 1.0);
}
