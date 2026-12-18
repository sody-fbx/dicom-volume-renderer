#pragma once

#include <array>
#include <string>

// 도킹 공간과 기본 배치 : 메인 창 전체를 도킹 공간으로 만들고, 첫 프레임에 뷰 네 칸(2 * 2)과 설정 패널(오른쪽)을 배치
// cells: 왼쪽 위, 오른쪽 위, 왼쪽 아래, 오른쪽 아래 칸에 넣을 뷰 창 이름
void DrawDockSpace(const std::array<std::string, 4>& cells, const char* settingsWindowName);
