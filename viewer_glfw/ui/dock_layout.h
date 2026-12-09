#pragma once

#include <string>
#include <vector>

// 도킹 공간과 기본 배치 : 메인 창 전체를 도킹 공간으로 만들고, 첫 프레임에 뷰 네 개(2 * 2)와 설정 패널(오른쪽)을 배치
// viewNames: 왼쪽 위, 오른쪽 위, 왼쪽 아래, 오른쪽 아래 순서의 뷰 창 이름 (4개 미만이면 남는 칸은 비워 둠)
void DrawDockSpace(const std::vector<std::string>& viewNames, const char* settingsWindowName);
