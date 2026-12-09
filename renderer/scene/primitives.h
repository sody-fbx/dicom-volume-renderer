#pragma once

#include "gl/mesh.h"

// 방향 큐브 생성 : 한 변이 1인 큐브.
[[nodiscard]] MeshData CreateOrientationCube();

// UV 구 생성 : 반지름 radius, 경도 방향 sectorCount, 위도 방향 stackCount
[[nodiscard]] MeshData CreateUvSphere(float radius, int sectorCount, int stackCount);

// 화면 사각형 생성 : NDC(-1~1) 전체를 덮는 사각형. 텍스처 좌표는 왼쪽 아래 (0, 0) ~ 오른쪽 위 (1, 1)
[[nodiscard]] MeshData CreateScreenQuad();
