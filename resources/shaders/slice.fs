// 버전 선언
#version 330 core

// 단계 간 입력 : 볼륨 텍스처 좌표 (3D)
in vec3 VolumeCoords;

// 최종 출력
out vec4 FragColor;

// 유니폼 : HU 볼륨 텍스처(GL_R16_SNORM), Window/Level(HU)
uniform sampler3D volume;
uniform float windowCenter;
uniform float windowWidth;

// SNORM 최댓값 : GL_R16_SNORM은 정수 c를 c / 32767로 읽음
const float SNORM_MAX = 32767.0;

void main()
{
    // HU 복원 : 정규화된 값(-1~1)에 32767을 곱해 원래 HU로 되돌림
    float hu = texture(volume, VolumeCoords).r * SNORM_MAX;

    // Window/Level : DICOM 선형 VOI 함수로 HU를 0~1 밝기로 
    float center = windowCenter - 0.5;
    float width = max(windowWidth - 1.0, 1e-4);
    float gray = clamp((hu - center) / width + 0.5, 0.0, 1.0);
    FragColor = vec4(vec3(gray), 1.0);
}
