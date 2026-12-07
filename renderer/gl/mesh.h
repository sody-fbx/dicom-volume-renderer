#pragma once

#include <glad/gl.h>

#include <glm/glm.hpp>

#include <vector>

// 정점
struct Vertex
{
    glm::vec3 Position;     // 모델 좌표계 위치
    glm::vec3 Normal;       // 모델 좌표계 법선(단위 벡터)
    glm::vec2 TexCoords;    // 텍스처 좌표
};

// 메시 데이터 : GPU에 올리기 전의 정점과 인덱스 (GL 없이 만들고 검사할 수 있음)
struct MeshData
{
    std::vector<Vertex> Vertices;
    std::vector<unsigned int> Indices;
};

// 메시 : 정점, 인덱스를 VAO/VBO/EBO에 올리고 glDrawElements로 그림
class Mesh
{
public:
    // 메시 생성 : MeshData를 GPU 버퍼에 올림
    explicit Mesh(const MeshData& data);

    ~Mesh();

    // 복사 금지 : VAO/VBO/EBO를 두 객체가 나눠 갖지 못함
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    // 이동 허용 : 핸들 세 개의 소유권을 넘기고 원래 객체는 0으로 비움
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    // 그리기 : VAO를 바인딩하고 인덱스 전체를 삼각형으로 그림 (셰이더는 호출 전에 Use)
    void Draw() const;

    [[nodiscard]] GLsizei GetIndexCount() const { return indexCount; }

private:
    // GL 객체 해제 : 가진 핸들을 지우고 0으로 비움 (소멸자와 이동 대입이 같이 씀)
    void Release();

    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;
    GLsizei indexCount = 0;
};
