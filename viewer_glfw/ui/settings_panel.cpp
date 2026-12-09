#include "ui/settings_panel.h"

#include "viewer_state.h"

#include "scene/scene_settings.h"
#include "scene/view.h"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <iterator>
#include <type_traits>

// 콤보 상자 항목 이름 : 각 enum class 값의 순서와 같아야 함
constexpr std::array LIGHT_SOURCE_NAMES{ "Point light (orbit)", "Headlight (per view)" };
constexpr std::array SHADING_NAMES{ "Phong", "Blinn-Phong" };
constexpr std::array PROJECTION_NAMES{ "Perspective", "Orthographic" };
constexpr std::array POST_EFFECT_NAMES{ "None", "Inversion", "Grayscale", "Sharpen", "Blur", "Edge detection" };

void DrawSettingsPanel(SceneSettings& settings, std::vector<View>& views, ViewerState& state)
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

    // 조명 설정
    if (ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen))
    {
        enumCombo("Light source", settings.LightSource, LIGHT_SOURCE_NAMES);
        enumCombo("Shading", settings.Shading, SHADING_NAMES);
        ImGui::SliderFloat("Ambient", &settings.AmbientStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Diffuse", &settings.DiffuseStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Specular", &settings.SpecularStrength, 0.0f, 1.0f);
        ImGui::Checkbox("A##show_ambient", &settings.ShowAmbient);
        ImGui::SameLine();
        ImGui::Checkbox("D##show_diffuse", &settings.ShowDiffuse);
        ImGui::SameLine();
        ImGui::Checkbox("S##show_specular", &settings.ShowSpecular);
        ImGui::SameLine();
        ImGui::TextDisabled("components");
        ImGui::Checkbox("Pause light", &settings.LightPaused);
        ImGui::SliderFloat("Orbit speed", &settings.LightOrbitSpeed, 0.0f, 3.0f, "%.2f rad/s");
    }

    // 법선 설정
    if (ImGui::CollapsingHeader("Normals", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::Checkbox("Use normal matrix", &settings.UseNormalMatrix);
        ImGui::Checkbox("Show normals as color", &settings.ShowNormals);
    }

    // 그리기 설정
    if (ImGui::CollapsingHeader("Rendering", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::Checkbox("Wireframe", &settings.Wireframe);
        ImGui::ColorEdit3("Background", &settings.ClearColor.x);
    }

    // 활성 뷰 설정 : 마지막으로 클릭한 뷰의 투영, 후처리, 카메라
    if (!views.empty() && ImGui::CollapsingHeader("Active view", ImGuiTreeNodeFlags_DefaultOpen))
    {
        View& view = views[static_cast<std::size_t>(state.ActiveView)];
        ImGui::Text("%s (%d x %d px)", view.GetName().c_str(), view.GetWidth(), view.GetHeight());

        ProjectionMode projection = view.GetProjectionMode();
        enumCombo("Projection", projection, PROJECTION_NAMES);
        view.SetProjectionMode(projection);

        PostEffect effect = view.GetPostEffect();
        enumCombo("Post effect", effect, POST_EFFECT_NAMES);
        view.SetPostEffect(effect);

        if (ImGui::Button("Reset camera (R)"))
            state.ResetViewRequested = true;
        ImGui::SameLine();
        if (ImGui::Button("Save view PNG (Shift+F12)"))
            state.ViewScreenshotRequested = true;
        if (!view.IsRotationEnabled())
            ImGui::TextDisabled("Rotation locked (fixed-direction view)");
    }

    // 조작 안내
    if (ImGui::CollapsingHeader("Controls"))
    {
        ImGui::BulletText("Click a view to make it active");
        ImGui::BulletText("LMB drag: rotate (3D view only)");
        ImGui::BulletText("RMB / MMB drag: pan, wheel: zoom");
        ImGui::BulletText("R: reset active view camera");
        ImGui::BulletText("F12: save window, Shift+F12: save active view");
        ImGui::BulletText("F2: draw-without-VAO test, ESC: quit");
    }

    ImGui::End();
}
