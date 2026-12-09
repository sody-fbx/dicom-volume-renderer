#pragma once

#include "scene/light.h"

#include <glm/glm.hpp>

// 장면 설정 : 조명 테스트 장면의 모든 뷰가 함께 쓰는 설정 값 (UI가 보여 주고 바꾸는 데이터)
struct SceneSettings
{
    // 조명
    LightType LightSource = LightType::POINT;           // 점광원(궤도) 또는 방향광(뷰마다 카메라 시선 방향의 헤드라이트)
    ShadingModel Shading = ShadingModel::PHONG;         // 정반사 계산 방식
    float AmbientStrength = 0.15f;                      // 주변광 세기 (0~1)
    float DiffuseStrength = 0.8f;                       // 난반사 세기 (0~1)
    float SpecularStrength = 1.0f;                      // 정반사 세기 (0~1)
    bool ShowAmbient = true;                            // 주변광 성분 표시
    bool ShowDiffuse = true;                            // 난반사 성분 표시
    bool ShowSpecular = true;                           // 정반사 성분 표시

    // 점광원 궤도
    bool LightPaused = false;                           // 궤도 회전 멈춤
    float LightOrbitSpeed = 0.6f;                       // 궤도 각속도(라디안/초)

    // 법선
    bool UseNormalMatrix = true;                        // false이면 일부러 틀린 mat3(model)로 법선 변환(02단계 비교용)
    bool ShowNormals = false;                           // 조명 대신 월드 법선을 색으로 표시

    // 그리기
    bool Wireframe = false;                             // 다각형을 선으로만 그림
    glm::vec3 ClearColor = glm::vec3(0.1f, 0.1f, 0.12f); // 뷰 배경색
};
