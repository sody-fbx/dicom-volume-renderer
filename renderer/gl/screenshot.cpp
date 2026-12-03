#include "gl/screenshot.h"

#include <glad/gl.h>

// stb_image_write 구현 : 헤더 전용 라이브러리의 구현을 이 파일에서 한 번만 컴파일
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

// 시각 문자열 : 현재 시각을 "YYYYMMDD_HHMMSS_mmm" 형식으로 생성
static std::string MakeTimestamp()
{
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t time = system_clock::to_time_t(now);
    const auto milliseconds = duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;

    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif

    std::ostringstream stream;
    stream << std::put_time(&localTime, "%Y%m%d_%H%M%S") << '_' << std::setw(3) << std::setfill('0') << milliseconds;
    return stream.str();
}

std::optional<std::filesystem::path> SaveScreenshot(int width, int height, const std::filesystem::path& directory)
{
    if (width <= 0 || height <= 0)
        return std::nullopt;

    // 저장 폴더 만들기 : captures/ 폴더가 없으면 생성
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    if (ec)
    {
        std::cerr << "ERROR::SCREENSHOT::CREATE_DIRECTORY_FAILED: " << directory.string() << " (" << ec.message() << ")\n";
        return std::nullopt;
    }

    // 픽셀 읽기 : back buffer에서 RGB 8비트로 읽음
    const int channels = 3;
    const std::size_t rowBytes = static_cast<std::size_t>(width) * channels;
    std::vector<unsigned char> pixels(rowBytes * static_cast<std::size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // 위아래 뒤집기 : GL은 왼쪽 아래가 원점이고 PNG는 왼쪽 위가 원점이라 줄 순서를 뒤집음
    for (int y = 0; y < height / 2; ++y)
    {
        unsigned char* top = pixels.data() + static_cast<std::size_t>(y) * rowBytes;
        unsigned char* bottom = pixels.data() + static_cast<std::size_t>(height - 1 - y) * rowBytes;
        std::swap_ranges(top, top + rowBytes, bottom);
    }

    // PNG 쓰기 : stb_image_write로 파일에 저장
    const std::filesystem::path filePath = directory / (MakeTimestamp() + ".png");
    const int ok = stbi_write_png(filePath.string().c_str(), width, height, channels, pixels.data(),
                                  static_cast<int>(rowBytes));
    if (ok == 0)
    {
        std::cerr << "ERROR::SCREENSHOT::WRITE_FAILED: " << filePath.string() << '\n';
        return std::nullopt;
    }
    return filePath;
}
