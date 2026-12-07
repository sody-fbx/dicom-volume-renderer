#pragma once

#include "gl/mesh.h"

// 방향 큐브 생성 : 한 변이 1인 큐브.
[[nodiscard]] MeshData CreateOrientationCube();

// UV 구 생성 : 반지름 radius, 경도 방향 sectorCount, 위도 방향 stackCount
[[nodiscard]] MeshData CreateUvSphere(float radius, int sectorCount, int stackCount);
