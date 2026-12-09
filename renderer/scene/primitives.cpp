#include "scene/primitives.h"

#include <glm/gtc/constants.hpp>

#include <array>
#include <cmath>

// 큐브 면 정의
struct CubeFace
{
    glm::vec3 Normal;       // 면 바깥쪽 법선
    glm::vec3 Right;        // 면을 밖에서 볼 때 오른쪽 축
    glm::vec3 Up;           // 면을 밖에서 볼 때 위쪽 축
    int AtlasColumn;        // 아틀라스에서 이 면이 들어 있는 칸의 열
    int AtlasRow;           // 아틀라스에서 이 면이 들어 있는 칸의 행
};

// 방향 큐브 면 : 화면 좌표(+X 오른쪽, +Y 위, +Z 화면 밖)에 환자 방향을 대응
const std::array CUBE_FACES{
    CubeFace{ { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 2, 0 },    // A (+Z)
    CubeFace{ { 0.0f, 0.0f, -1.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, 0, 1 },  // P (-Z)
    CubeFace{ { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 1.0f, 0.0f }, 1, 0 },   // L (+X)
    CubeFace{ { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 0, 0 },   // R (-X)
    CubeFace{ { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, 1, 1 },   // S (+Y)
    CubeFace{ { 0.0f, -1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 2, 1 },   // I (-Y)
};

// 아틀라스 크기 : 3열 * 2행
constexpr float ATLAS_COLUMNS = 3.0f;
constexpr float ATLAS_ROWS = 2.0f;

MeshData CreateOrientationCube()
{
    // 사각형 네 모서리 : (s, t)는 면 안의 0~1 좌표. 왼쪽 아래 -> 오른쪽 아래 -> 오른쪽 위 -> 왼쪽 위
    const std::array corners{ glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f),
                              glm::vec2(0.0f, 1.0f) };

    MeshData data;
    data.Vertices.reserve(CUBE_FACES.size() * 4);
    data.Indices.reserve(CUBE_FACES.size() * 6);
    for (const CubeFace& face : CUBE_FACES)
    {
        const auto base = static_cast<unsigned int>(data.Vertices.size());
        for (const glm::vec2& st : corners)
        {
            // 위치 : 면 중심(법선 * 0.5)에서 오른쪽/위쪽 축으로 +-0.5
            const glm::vec3 position = face.Normal * 0.5f + face.Right * (st.x - 0.5f) + face.Up * (st.y - 0.5f);
            // 아틀라스 좌표 : 칸 위치 + 칸 안의 (s, t)를 전체 크기로 나눔
            const glm::vec2 atlas((static_cast<float>(face.AtlasColumn) + st.x) / ATLAS_COLUMNS,
                                  ((ATLAS_ROWS - 1.0f - static_cast<float>(face.AtlasRow)) + st.y) / ATLAS_ROWS);
            // 면 법선 : 네 정점 모두 같은 면 법선을 가짐
            data.Vertices.push_back(Vertex{ position, face.Normal, atlas });
        }
        // 삼각형 인덱스 : (0, 1, 2), (0, 2, 3). 둘 다 바깥에서 볼 때 반시계
        data.Indices.insert(data.Indices.end(), { base + 0, base + 1, base + 2, base + 0, base + 2, base + 3 });
    }
    return data;
}

MeshData CreateUvSphere(float radius, int sectorCount, int stackCount)
{
    MeshData data;
    data.Vertices.reserve(static_cast<std::size_t>((sectorCount + 1) * (stackCount + 1)));
    data.Indices.reserve(static_cast<std::size_t>(sectorCount * stackCount * 6));

    // 정점 격자 : 위도 phi(-90도=아래 ~ +90도=위) * 경도 theta(-180도 ~ +180도)
    const float pi = glm::pi<float>();
    for (int i = 0; i <= stackCount; ++i)
    {
        const float v = static_cast<float>(i) / static_cast<float>(stackCount);
        const float phi = -0.5f * pi + v * pi;
        for (int j = 0; j <= sectorCount; ++j)
        {
            const float u = static_cast<float>(j) / static_cast<float>(sectorCount);
            const float theta = -pi + u * 2.0f * pi;
            const glm::vec3 normal(std::cos(phi) * std::sin(theta), std::sin(phi), std::cos(phi) * std::cos(theta));
            data.Vertices.push_back(Vertex{ normal * radius, normal, glm::vec2(u, v) });
        }
    }

    // 삼각형 인덱스 : 격자 한 칸(k1 아래-왼쪽, k1+1 아래-오른쪽, k2+1 위-오른쪽, k2 위-왼쪽)을 삼각형 2개로
    const auto rowLength = static_cast<unsigned int>(sectorCount + 1);
    for (int i = 0; i < stackCount; ++i)
    {
        for (int j = 0; j < sectorCount; ++j)
        {
            const unsigned int k1 = static_cast<unsigned int>(i) * rowLength + static_cast<unsigned int>(j);
            const unsigned int k2 = k1 + rowLength;
            if (i != 0)
                data.Indices.insert(data.Indices.end(), { k1, k1 + 1, k2 + 1 });
            if (i != stackCount - 1)
                data.Indices.insert(data.Indices.end(), { k1, k2 + 1, k2 });
        }
    }
    return data;
}

MeshData CreateScreenQuad()
{
    // 화면 사각형 정점 : z = 0 평면의 네 모서리. 정점 셰이더가 변환 없이 그대로 클립 좌표로 씀
    MeshData data;
    data.Vertices = {
        Vertex{ { -1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f } },
        Vertex{ { 1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f } },
        Vertex{ { 1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f } },
        Vertex{ { -1.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f } },
    };
    // 화면 사각형 인덱스 : 반시계(CCW) 삼각형 두 개
    data.Indices = { 0, 1, 2, 0, 2, 3 };
    return data;
}
