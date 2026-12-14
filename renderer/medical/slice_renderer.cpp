#include "medical/slice_renderer.h"

#include "gl/framebuffer.h"
#include "medical/slice_view.h"
#include "scene/primitives.h"

#include <algorithm>
#include <cstddef>
#include <utility>

// 단면 뷰 배경색 : 영상 밖 영역 (진단용 뷰어 관례대로 검정)
constexpr float SLICE_CLEAR_GRAY = 0.0f;

std::optional<SliceRenderer> SliceRenderer::Create(const std::filesystem::path& resourceDir)
{
    const std::filesystem::path shaderDir = resourceDir / "shaders";
    std::optional<Shader> shader = Shader::Load(shaderDir / "slice.vs", shaderDir / "slice.fs");
    if (!shader)
        return std::nullopt;
    return SliceRenderer(std::move(*shader), Mesh(CreateScreenQuad()));
}

SliceRenderer::SliceRenderer(Shader shader, Mesh quad)
    : sliceShader(std::move(shader)), quadMesh(std::move(quad))
{
}

void SliceRenderer::SetVolume(std::shared_ptr<const DicomVolume> newVolume, SliceView& view)
{
    volume = std::move(newVolume);
    uploadedSlice = -1;
    sliceTexture.reset();
    if (!volume)
        return;

    // 텍스처 생성 : 열 수 X 행 수 크기의 빈 GL_R16_SNORM 텍스처 (내용은 Update에서 올림)
    const VolumeGeometry& geometry = volume->Geometry;
    sliceTexture = Texture::CreateR16Snorm(geometry.Dimensions.x, geometry.Dimensions.y, nullptr);
    uploadedLinear = true;

    // 설정 초기화 : 가운데 단면, DICOM 권장 창(없으면 첫 프리셋)
    settings.SliceIndex = geometry.Dimensions.z / 2;
    settings.Window = volume->DefaultWindow.value_or(WINDOW_PRESETS.front().Window);

    // 표시 방향 : 저장된 행/열 방향을 보고 표준 방향이 되도록 뒤집을 축을 정함
    flip = StandardSliceFlip(geometry.Direction[0], geometry.Direction[1]);

    // 단면 크기 : 열 수 X 열 간격, 행 수 X 행 간격 (mm)
    const glm::vec2 planeSize(static_cast<float>(geometry.Dimensions.x * geometry.Spacing.x),
                              static_cast<float>(geometry.Dimensions.y * geometry.Spacing.y));
    view.SetPlaneSize(planeSize);
}

int SliceRenderer::GetSliceCount() const
{
    return volume ? volume->Geometry.Dimensions.z : 0;
}

void SliceRenderer::Update()
{
    if (!volume || !sliceTexture)
        return;

    // 범위 제한 : UI가 넣은 값이 범위를 벗어나도 여기서 바로잡음
    settings.SliceIndex = std::clamp(settings.SliceIndex, 0, GetSliceCount() - 1);
    settings.Window.Width = std::max(settings.Window.Width, MIN_WINDOW_WIDTH);

    // 바뀐 것만 GL에 반영 : 단면 번호가 바뀌면 업로드, 보간 방식이 바뀌면 필터 변경
    if (settings.SliceIndex != uploadedSlice)
        UploadSlice();
    if (settings.LinearInterpolation != uploadedLinear)
    {
        sliceTexture->SetFilter(settings.LinearInterpolation ? GL_LINEAR : GL_NEAREST);
        uploadedLinear = settings.LinearInterpolation;
    }
}

void SliceRenderer::UploadSlice()
{
    // 단면 시작 위치 : k번 슬라이스의 첫 복셀 (i = 0, j = 0, k)
    const glm::ivec3& dimensions = volume->Geometry.Dimensions;
    const std::size_t offset = VoxelOffset(dimensions, glm::ivec3(0, 0, settings.SliceIndex));
    sliceTexture->UpdateR16Snorm(volume->Voxels.data() + offset);
    uploadedSlice = settings.SliceIndex;
}

void SliceRenderer::Render(const SliceView& view) const
{
    // FBO 준비 : 바인딩, 배경 지우기, 깊이 테스트 끄기(평면 하나만 그림)
    view.GetFramebuffer().Bind();
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glClearColor(SLICE_CLEAR_GRAY, SLICE_CLEAR_GRAY, SLICE_CLEAR_GRAY, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (volume && sliceTexture)
    {
        // 단면 그리기 : 0번 유닛에 단면 텍스처, 유니폼으로 투영/크기/창을 넘기고 사각형 하나
        sliceShader.Use();
        sliceShader.SetMat4("projection", view.GetProjectionMatrix());
        sliceShader.SetVec2("planeSize", view.GetPlaneSize());
        sliceShader.SetVec2("flip", glm::vec2(flip.Horizontal ? 1.0f : 0.0f, flip.Vertical ? 1.0f : 0.0f));
        sliceShader.SetFloat("windowCenter", settings.Window.Center);
        sliceShader.SetFloat("windowWidth", settings.Window.Width);
        sliceShader.SetInt("slice", 0);
        sliceTexture->Bind(0);
        quadMesh.Draw();
    }

    glEnable(GL_DEPTH_TEST);
    Framebuffer::BindDefault();
}

void SliceRenderer::ScrollSlice(int delta)
{
    SetSlice(settings.SliceIndex + delta);
}

void SliceRenderer::SetSlice(int index)
{
    settings.SliceIndex = volume ? std::clamp(index, 0, GetSliceCount() - 1) : 0;
}

void SliceRenderer::AdjustWindowLevel(float dxPixels, float dyPixels)
{
    settings.Window = AdjustWindowByDrag(settings.Window, dxPixels, dyPixels);
}

void SliceRenderer::SetWindowLevel(const WindowLevel& window)
{
    settings.Window = WindowLevel{ window.Center, std::max(window.Width, MIN_WINDOW_WIDTH) };
}

std::optional<VoxelProbe> SliceRenderer::Probe(const SliceView& view, float px, float py) const
{
    if (!volume)
        return std::nullopt;

    // 화면 -> 평면(mm) -> 복셀 번호 : 그릴 때와 같은 뒤집기(flip)를 되돌려 저장된 열/행 번호를 얻음
    const VolumeGeometry& geometry = volume->Geometry;
    const glm::ivec3 index(PlaneToPixel(geometry, glm::dvec2(view.PixelToPlane(px, py)), flip), settings.SliceIndex);
    const std::optional<std::int16_t> hu = GetVoxel(*volume, index);
    if (!hu)
        return std::nullopt;

    return VoxelProbe{ index, IndexToPatient(geometry, glm::dvec3(index)), *hu };
}

std::optional<OrientationLabels> SliceRenderer::GetOrientationLabels() const
{
    // 축상 단면의 화면 방향 : 화면 오른쪽 = 열 번호 i가 늘어나는 방향, 화면 아래 = 행 번호 j가 늘어나는 방향. 뒤집은 축은 반대 방향
    if (!volume)
        return std::nullopt;
    const glm::dmat3& direction = volume->Geometry.Direction;
    return MakeOrientationLabels(flip.Horizontal ? -direction[0] : direction[0],
                                 flip.Vertical ? -direction[1] : direction[1]);
}
