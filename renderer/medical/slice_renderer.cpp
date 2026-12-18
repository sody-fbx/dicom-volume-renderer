#include "medical/slice_renderer.h"

#include "gl/framebuffer.h"
#include "medical/slice_view.h"
#include "scene/primitives.h"

#include <algorithm>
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

bool SliceRenderer::SetVolume(std::shared_ptr<const DicomVolume> newVolume, std::vector<SliceView>& views)
{
    // 이전 볼륨 정리 : 새 텍스처를 만들기 전에 이전 텍스처를 먼저 지움
    volume.reset();
    volumeTexture.reset();
    measurements.Clear();
    if (!newVolume)
        return true;

    // 텍스처 생성 : HU 배열 전체를 3D 텍스처로 올림
    const VolumeGeometry& geometry = newVolume->Geometry;
    volumeTexture = VolumeTexture::Create(geometry.Dimensions, newVolume->Voxels.data());
    if (!volumeTexture)
        return false;
    uploadedLinear = true;
    volume = std::move(newVolume);

    // 단면 평면 : 세 방향마다 쓸 복셀 축, 뒤집기, 크기를 정함
    for (const SliceAxis axis : SLICE_AXES)
        planes[AxisIndex(axis)] = MakeSlicePlane(geometry, axis);

    // 설정 초기화 : 볼륨 가운데 복셀, DICOM 권장 창(없으면 첫 프리셋)
    settings.Crosshair = geometry.Dimensions / 2;
    settings.Window = volume->DefaultWindow.value_or(WINDOW_PRESETS.front().Window);

    // 단면 크기 : 뷰마다 자기 방향의 가로/세로 길이(mm)
    for (SliceView& view : views)
        view.SetPlaneSize(glm::vec2(GetPlaneSize(GetPlane(view.GetAxis()))));
    return true;
}

int SliceRenderer::GetSliceCount(SliceAxis axis) const
{
    return volume ? GetPlane(axis).SliceCount : 0;
}

int SliceRenderer::GetSliceIndex(SliceAxis axis) const
{
    return settings.Crosshair[GetPlane(axis).NormalAxis];
}

void SliceRenderer::Update()
{
    if (!volume || !volumeTexture)
        return;

    // 범위 제한 : UI가 넣은 값이 범위를 벗어나도 여기서 바로잡음
    settings.Crosshair = glm::clamp(settings.Crosshair, glm::ivec3(0), volume->Geometry.Dimensions - 1);
    settings.Window.Width = std::max(settings.Window.Width, MIN_WINDOW_WIDTH);

    // 바뀐 것만 GL에 반영 : 보간 방식이 바뀌면 필터 변경
    if (settings.LinearInterpolation != uploadedLinear)
    {
        volumeTexture->SetFilter(settings.LinearInterpolation ? GL_LINEAR : GL_NEAREST);
        uploadedLinear = settings.LinearInterpolation;
    }
}

void SliceRenderer::Render(const SliceView& view) const
{
    // FBO 준비 : 바인딩, 배경 지우기, 깊이 테스트 끄기(평면 하나만 그림)
    view.GetFramebuffer().Bind();
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glClearColor(SLICE_CLEAR_GRAY, SLICE_CLEAR_GRAY, SLICE_CLEAR_GRAY, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (volume && volumeTexture)
    {
        // 단면 그리기 : 0번 유닛에 볼륨 텍스처, 유니폼으로 투영/크기/단면 위치/창을 넘기고 사각형 하나
        const SliceAxis axis = view.GetAxis();
        const SliceTextureFrame frame = MakeSliceTextureFrame(GetPlane(axis), GetSliceIndex(axis));
        sliceShader.Use();
        sliceShader.SetMat4("projection", view.GetProjectionMatrix());
        sliceShader.SetVec2("planeSize", view.GetPlaneSize());
        sliceShader.SetVec3("sliceOrigin", frame.Origin);
        sliceShader.SetVec3("sliceRight", frame.Right);
        sliceShader.SetVec3("sliceDown", frame.Down);
        sliceShader.SetFloat("windowCenter", settings.Window.Center);
        sliceShader.SetFloat("windowWidth", settings.Window.Width);
        sliceShader.SetInt("volume", 0);
        volumeTexture->Bind(0);
        quadMesh.Draw();
    }

    // 상태 복귀 : 깊이 테스트를 켜고, 셰이더를 끄고, 기본 프레임버퍼로 되돌림
    glEnable(GL_DEPTH_TEST);
    glUseProgram(0);
    Framebuffer::BindDefault();
}

void SliceRenderer::ScrollSlice(SliceAxis axis, int delta)
{
    SetSlice(axis, GetSliceIndex(axis) + delta);
}

void SliceRenderer::SetSlice(SliceAxis axis, int index)
{
    if (volume)
        settings.Crosshair[GetPlane(axis).NormalAxis] = std::clamp(index, 0, GetSliceCount(axis) - 1);
}

void SliceRenderer::AdjustWindowLevel(float dxPixels, float dyPixels)
{
    settings.Window = AdjustWindowByDrag(settings.Window, dxPixels, dyPixels);
}

void SliceRenderer::SetWindowLevel(const WindowLevel& window)
{
    settings.Window = WindowLevel{ window.Center, std::max(window.Width, MIN_WINDOW_WIDTH) };
}

void SliceRenderer::MoveCrosshair(const SliceView& view, float px, float py)
{
    if (!volume)
        return;

    // 화면 -> 복셀 : 이 뷰의 가로/세로 축 값만 바뀌고, 단면을 넘기는 축은 지금 번호 그대로
    const SliceAxis axis = view.GetAxis();
    const glm::ivec3 index = PlaneToVoxelIndex(GetPlane(axis), glm::dvec2(view.PixelToPlane(px, py)), GetSliceIndex(axis));
    settings.Crosshair = glm::clamp(index, glm::ivec3(0), volume->Geometry.Dimensions - 1);
}

std::optional<glm::vec2> SliceRenderer::GetCrosshairPosition(const SliceView& view) const
{
    if (!volume)
        return std::nullopt;
    return view.PlaneToScreen(glm::vec2(VoxelToPlane(GetPlane(view.GetAxis()), glm::dvec3(settings.Crosshair))));
}

void SliceRenderer::BeginMeasurement(const SliceView& view, MeasurementType type, float px, float py)
{
    // 단면 밖에서 누르면 시작하지 않음
    if (!Probe(view, px, py))
        return;
    const SlicePlane& plane = GetPlane(view.GetAxis());
    const int sliceIndex = GetSliceIndex(view.GetAxis());
    measurements.Begin(*volume, plane, sliceIndex, type,
                       PlaneToVoxel(plane, glm::dvec2(view.PixelToPlane(px, py)), sliceIndex));
}

void SliceRenderer::UpdateMeasurement(const SliceView& view, float px, float py)
{
    if (!volume)
        return;
    const SlicePlane& plane = GetPlane(view.GetAxis());
    measurements.Update(*volume, plane,
                        PlaneToVoxel(plane, glm::dvec2(view.PixelToPlane(px, py)), GetSliceIndex(view.GetAxis())));
}

void SliceRenderer::FinishMeasurement()
{
    if (volume)
        measurements.Finish(*volume);
}

std::optional<ScreenSegment> SliceRenderer::GetMeasurementSegment(const SliceView& view, const Measurement& item) const
{
    // 보이는 측정만 : 같은 방향, 같은 번호의 단면에 그린 것
    const SliceAxis axis = view.GetAxis();
    if (!volume || item.Axis != axis || item.SliceIndex != GetSliceIndex(axis))
        return std::nullopt;
    const SlicePlane& plane = GetPlane(axis);
    return ScreenSegment{ view.PlaneToScreen(glm::vec2(VoxelToPlane(plane, item.Start))),
                          view.PlaneToScreen(glm::vec2(VoxelToPlane(plane, item.End))) };
}

std::optional<VoxelProbe> SliceRenderer::Probe(const SliceView& view, float px, float py) const
{
    if (!volume)
        return std::nullopt;

    // 화면 -> 평면(mm) -> 복셀 번호 : 그릴 때와 같은 평면(축, 뒤집기)으로 저장된 번호를 얻음
    const SliceAxis axis = view.GetAxis();
    const glm::ivec3 index = PlaneToVoxelIndex(GetPlane(axis), glm::dvec2(view.PixelToPlane(px, py)), GetSliceIndex(axis));
    const std::optional<std::int16_t> hu = GetVoxel(*volume, index);
    if (!hu)
        return std::nullopt;

    return VoxelProbe{ index, IndexToPatient(volume->Geometry, glm::dvec3(index)), *hu };
}

std::optional<OrientationLabels> SliceRenderer::GetOrientationLabels(SliceAxis axis) const
{
    // 화면 방향 글자 : 평면이 기억하는 화면 오른쪽/아래쪽의 환자 방향에서 계산
    if (!volume)
        return std::nullopt;
    const SlicePlane& plane = GetPlane(axis);
    return MakeOrientationLabels(plane.ScreenRight, plane.ScreenDown);
}
