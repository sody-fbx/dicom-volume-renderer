#pragma once

#include <filesystem>
#include <optional>

// 스크린샷 저장 : 현재 바인딩된 읽기 프레임버퍼(기본 프레임버퍼면 back buffer, FBO면 색 첨부 0번)의 픽셀을 읽어 PNG로 저장하고, 저장한 경로를 반환
[[nodiscard]] std::optional<std::filesystem::path> SaveScreenshot(int width, int height,
                                                                const std::filesystem::path& directory);
