#include "gl/mesh.h"

#include <cstddef>
#include <utility>

Mesh::Mesh(const MeshData& data)        // 현재 GL 컨텍스트가 있어야 함
    : indexCount(static_cast<GLsizei>(data.Indices.size()))
{
    // 버퍼 생성 : VAO 하나에 VBO(정점)와 EBO(인덱스)를 연결
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.Vertices.size() * sizeof(Vertex)),
                 data.Vertices.data(), GL_STATIC_DRAW);

    // EBO 연결 : VAO가 바인딩된 상태에서 GL_ELEMENT_ARRAY_BUFFER를 바인딩하면 그 EBO가 VAO에 기록됨
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.Indices.size() * sizeof(unsigned int)),
                 data.Indices.data(), GL_STATIC_DRAW);

    // 정점 속성 설정 : stride와 오프셋은 Vertex 구조체에서 계산
    constexpr GLsizei stride = sizeof(Vertex);
    // 위치
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, Position)));
    glEnableVertexAttribArray(0);
    // 법선
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, Normal)));
    glEnableVertexAttribArray(1);
    // 텍스처 좌표
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, TexCoords)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

Mesh::~Mesh()
{
    Release();
}

Mesh::Mesh(Mesh&& other) noexcept
    : VAO(std::exchange(other.VAO, 0))
    , VBO(std::exchange(other.VBO, 0))
    , EBO(std::exchange(other.EBO, 0))
    , indexCount(std::exchange(other.indexCount, 0))
{
}

Mesh& Mesh::operator=(Mesh&& other) noexcept
{
    // 이동 대입 : 내가 갖고 있던 버퍼를 지우고 상대의 핸들을 가져옴
    if (this != &other)
    {
        Release();
        VAO = std::exchange(other.VAO, 0);
        VBO = std::exchange(other.VBO, 0);
        EBO = std::exchange(other.EBO, 0);
        indexCount = std::exchange(other.indexCount, 0);
    }
    return *this;
}

void Mesh::Draw() const
{
    // 인덱스 그리기 : 바인딩된 VAO의 EBO에서 unsigned int 인덱스를 읽음
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::Release()
{
    // GL 객체 삭제 : glDelete*는 0을 무시하므로 이동으로 비워진 객체도 안전함
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    VAO = 0;
    VBO = 0;
    EBO = 0;
    indexCount = 0;
}
