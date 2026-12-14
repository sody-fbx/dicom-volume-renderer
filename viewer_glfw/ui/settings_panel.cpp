#include "ui/settings_panel.h"

#include "viewer_state.h"

#include "medical/dicom_volume.h"
#include "medical/slice_renderer.h"
#include "medical/slice_view.h"
#include "medical/window_level.h"
#include "scene/scene_settings.h"
#include "scene/view.h"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <memory>
#include <type_traits>
#include <vector>

// 콤보 상자 항목 이름 : 각 enum class 값의 순서와 같아야 함
constexpr std::array LIGHT_SOURCE_NAMES{ "Point light (orbit)", "Headlight (per view)" };
constexpr std::array SHADING_NAMES{ "Phong", "Blinn-Phong" };
constexpr std::array PROJECTION_NAMES{ "Perspective", "Orthographic" };
constexpr std::array POST_EFFECT_NAMES{ "None", "Inversion", "Grayscale", "Sharpen", "Blur", "Edge detection" };

// Window/Level 슬라이더 범위 : CT HU 범위를 덮는 값
constexpr float WINDOW_CENTER_MIN = -1100.0f;
constexpr float WINDOW_CENTER_MAX = 3000.0f;
constexpr float WINDOW_WIDTH_MAX = 4000.0f;

// DICOM 섹션 : 폴더, 시리즈 목록, 읽기 버튼, 진행 상황, 읽은 볼륨 정보
static void DrawDicomSection(SliceRenderer& sliceRenderer, ViewerState& state)
{
    const bool busy = state.Scanning || state.Loading;

    ImGui::TextWrapped("Folder: %s", state.DicomRoot.string().c_str());
    ImGui::BeginDisabled(busy);
    if (ImGui::Button("Scan"))
        state.ScanRequested = true;
    ImGui::EndDisabled();

    // 시리즈 목록 : 폴더 이름 | Modality | 슬라이스 수 | 설명
    if (ImGui::BeginListBox("##series", ImVec2(-1.0f, ImGui::GetTextLineHeightWithSpacing() * 5.0f)))
    {
        for (std::size_t i = 0; i < state.SeriesList.size(); ++i)
        {
            const DicomSeriesInfo& series = state.SeriesList[i];
            char label[256];
            std::snprintf(label, sizeof(label), "%s | %s | %zu img | %s##%zu",
                          series.Directory.filename().string().c_str(), series.Modality.c_str(),
                          series.FileNames.size(), series.SeriesDescription.c_str(), i);
            if (ImGui::Selectable(label, static_cast<int>(i) == state.SelectedSeries))
                state.SelectedSeries = static_cast<int>(i);
        }
        ImGui::EndListBox();
    }

    ImGui::BeginDisabled(busy || state.SelectedSeries < 0);
    if (ImGui::Button("Load selected series"))
        state.LoadRequested = true;
    ImGui::EndDisabled();

    if (state.Loading)
        ImGui::ProgressBar(state.LoadProgress, ImVec2(-1.0f, 0.0f));
    if (!state.StatusMessage.empty())
        ImGui::TextDisabled("%s", state.StatusMessage.c_str());

    // 데이터 없음 안내 : 찾기가 끝났는데 시리즈가 없으면 데이터를 받는 방법을 알려 줌
    if (!busy && !state.ScanRequested && state.SeriesList.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.8f, 0.3f, 1.0f));
        ImGui::TextWrapped("No CT data in this folder. Medical data is not included in the repository. "
                           "Download a public CT series as described in README.md (\"Data\"), then press Scan.");
        ImGui::PopStyleColor();
    }

    // 볼륨 정보 : 크기, 간격, 장비 종류, Rescale 값, 권장 창
    if (const std::shared_ptr<const DicomVolume>& volume = sliceRenderer.GetVolume(); volume)
    {
        const VolumeGeometry& geometry = volume->Geometry;
        ImGui::Separator();
        ImGui::Text("%s  %s", volume->Modality.c_str(), volume->SeriesDescription.c_str());
        ImGui::Text("Size    : %d x %d x %d", geometry.Dimensions.x, geometry.Dimensions.y, geometry.Dimensions.z);
        ImGui::Text("Spacing : %.3f x %.3f x %.3f mm", geometry.Spacing.x, geometry.Spacing.y, geometry.Spacing.z);
        ImGui::Text("Rescale : slope %g, intercept %g", volume->RescaleSlope, volume->RescaleIntercept);
        if (volume->DefaultWindow)
            ImGui::Text("DICOM window: W %.0f L %.0f", volume->DefaultWindow->Width, volume->DefaultWindow->Center);
    }
}

// 단면 섹션 : 단면 번호, Window/Level, 프리셋, 보간, 방향 글자
static void DrawSliceSection(SliceRenderer& sliceRenderer)
{
    const std::shared_ptr<const DicomVolume>& volume = sliceRenderer.GetVolume();
    if (!volume)
    {
        ImGui::TextDisabled("Load a series first");
        return;
    }

    // 단면 슬라이더 : 화면 오버레이("Im: 21 / 40")와 같게 1부터 보여 주고, 코어에는 0부터인 번호로 돌려 넣음
    SliceSettings& settings = sliceRenderer.GetSettings();
    int displayedSlice = settings.SliceIndex + 1;
    if (ImGui::SliderInt("Slice##slice_index",&displayedSlice, 1, sliceRenderer.GetSliceCount()))
        sliceRenderer.SetSlice(displayedSlice - 1);
    ImGui::DragFloat("Window level", &settings.Window.Center, 1.0f, WINDOW_CENTER_MIN, WINDOW_CENTER_MAX, "%.0f HU");
    ImGui::DragFloat("Window width", &settings.Window.Width, 1.0f, MIN_WINDOW_WIDTH, WINDOW_WIDTH_MAX, "%.0f HU");

    // 프리셋 버튼 : 한 줄에 세 개씩
    for (std::size_t i = 0; i < WINDOW_PRESETS.size(); ++i)
    {
        if (i % 3 != 0)
            ImGui::SameLine();
        if (ImGui::Button(WINDOW_PRESETS[i].Name, ImVec2(ImGui::GetContentRegionAvail().x / 3.0f - 4.0f, 0.0f)))
            sliceRenderer.SetWindowLevel(WINDOW_PRESETS[i].Window);
    }
    if (volume->DefaultWindow && ImGui::Button("DICOM default window"))
        sliceRenderer.SetWindowLevel(*volume->DefaultWindow);

    ImGui::Checkbox("Linear interpolation", &settings.LinearInterpolation);
    ImGui::Checkbox("Orientation labels", &settings.ShowOrientationLabels);
}

void DrawSettingsPanel(SceneSettings& sceneSettings, std::vector<View>& sceneViews, SliceRenderer& sliceRenderer,
                       SliceView& sliceView, ViewerState& state)
{
    // enum 콤보 상자 : enum class 값 하나를 이름 배열로 고르는 콤보 상자
    const auto enumCombo = [](const char* label, auto& value, const auto& names)
    {
        int index = static_cast<int>(value);
        if (ImGui::Combo(label, &index, names.data(), static_cast<int>(std::size(names))))
            value = static_cast<std::remove_reference_t<decltype(value)>>(index);
    };

    ImGui::Begin("Settings");

    // 성능 : ImGui가 최근 프레임들로 평균 낸 FPS
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::Text("%.1f FPS (%.2f ms)", io.Framerate, 1000.0f / io.Framerate);
    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "Not for diagnostic use");
    ImGui::Separator();

    // DICOM과 단면
    if (ImGui::CollapsingHeader("DICOM", ImGuiTreeNodeFlags_DefaultOpen))
        DrawDicomSection(sliceRenderer, state);
    if (ImGui::CollapsingHeader("Slice", ImGuiTreeNodeFlags_DefaultOpen))
        DrawSliceSection(sliceRenderer);

    // 활성 뷰 설정 : 단면 뷰는 배율과 초기화, 장면 뷰는 투영/후처리/카메라
    const bool sceneActive = state.ActiveKind == ViewKind::SCENE && state.ActiveSceneView >= 0 &&
                             static_cast<std::size_t>(state.ActiveSceneView) < sceneViews.size();
    if (ImGui::CollapsingHeader("Active view", ImGuiTreeNodeFlags_DefaultOpen))
    {
        View* sceneView = sceneActive ? &sceneViews[static_cast<std::size_t>(state.ActiveSceneView)] : nullptr;
        if (sceneView == nullptr)
        {
            ImGui::Text("%s (%d x %d px, %.3f mm/px)", sliceView.GetName().c_str(), sliceView.GetWidth(),
                        sliceView.GetHeight(), sliceView.GetMmPerPixel());
        }
        else
        {
            ImGui::Text("%s (%d x %d px)", sceneView->GetName().c_str(), sceneView->GetWidth(), sceneView->GetHeight());
            ProjectionMode projection = sceneView->GetProjectionMode();
            enumCombo("Projection", projection, PROJECTION_NAMES);
            sceneView->SetProjectionMode(projection);
            PostEffect effect = sceneView->GetPostEffect();
            enumCombo("Post effect", effect, POST_EFFECT_NAMES);
            sceneView->SetPostEffect(effect);
        }
        if (ImGui::Button("Reset camera (R)"))
            state.ResetViewRequested = true;
        ImGui::SameLine();
        if (ImGui::Button("Save view PNG (Shift+F12)"))
            state.ViewScreenshotRequested = true;
        if (sceneView != nullptr && !sceneView->IsRotationEnabled())
            ImGui::TextDisabled("Rotation locked (fixed-direction view)");
    }

    // 3D 테스트 장면 설정 : 02~03단계의 조명 장면 (07단계에서 볼륨 렌더링으로 바뀔 자리). 기본으로 접어 둠
    if (ImGui::CollapsingHeader("3D test scene: lighting"))
    {
        enumCombo("Light source", sceneSettings.LightSource, LIGHT_SOURCE_NAMES);
        enumCombo("Shading", sceneSettings.Shading, SHADING_NAMES);
        ImGui::SliderFloat("Ambient", &sceneSettings.AmbientStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Diffuse", &sceneSettings.DiffuseStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Specular", &sceneSettings.SpecularStrength, 0.0f, 1.0f);
        ImGui::Checkbox("A##show_ambient", &sceneSettings.ShowAmbient);
        ImGui::SameLine();
        ImGui::Checkbox("D##show_diffuse", &sceneSettings.ShowDiffuse);
        ImGui::SameLine();
        ImGui::Checkbox("S##show_specular", &sceneSettings.ShowSpecular);
        ImGui::SameLine();
        ImGui::TextDisabled("components");
        ImGui::Checkbox("Pause light", &sceneSettings.LightPaused);
        ImGui::SliderFloat("Orbit speed", &sceneSettings.LightOrbitSpeed, 0.0f, 3.0f, "%.2f rad/s");
    }
    if (ImGui::CollapsingHeader("3D test scene: normals & rendering"))
    {
        ImGui::Checkbox("Use normal matrix", &sceneSettings.UseNormalMatrix);
        ImGui::Checkbox("Show normals as color", &sceneSettings.ShowNormals);
        ImGui::Checkbox("Wireframe", &sceneSettings.Wireframe);
        ImGui::ColorEdit3("Background", &sceneSettings.ClearColor.x);
    }

    // 조작 안내
    if (ImGui::CollapsingHeader("Controls"))
    {
        ImGui::BulletText("Click a view to make it active");
        ImGui::BulletText("Axial: wheel / Up / Down / PgUp / PgDn = slice");
        ImGui::BulletText("Axial: LMB drag = window/level");
        ImGui::BulletText("Axial: MMB drag = pan, RMB drag / Ctrl+wheel = zoom");
        ImGui::BulletText("3D views: LMB rotate (perspective only), RMB/MMB pan, wheel zoom");
        ImGui::BulletText("R: reset active view camera");
        ImGui::BulletText("F12: save window, Shift+F12: save active view");
        ImGui::BulletText("F2: draw-without-VAO test, ESC: quit");
    }

    ImGui::End();
}
