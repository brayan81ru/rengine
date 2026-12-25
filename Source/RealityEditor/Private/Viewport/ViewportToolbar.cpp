#include <RealityEditor/Viewport/ViewportToolbar.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::string_view kDebugView = "r.Debug.View";
constexpr std::string_view kSpeed = "sys.Editor.Camera.Speed";

// By the value of renderer::SceneDebugView.
constexpr std::array kViewNames{
    "Rendered",      "Base Color",       "World Normal",      "Roughness",        "Metallic",
    "Reflectance",   "Occlusion",        "Emissive",          "Depth",            "Shadow Cascades",
    "Shadow Texels", "Shadow Penumbra",  "Shadow Visibility", "Local Texels",     "Local Penumbra",
    "Local Visibility", "Local Count",   "Shadow Atlas",      "Ray Base Color",   "Ray Depth Error",
    "Ray Motion",
};

} // namespace

ViewportToolbar::ViewportToolbar(core::CVarRegistry& cvars) noexcept
    : m_cvars(cvars)
{
}

void ViewportToolbar::AddTool(std::function<void()> draw)
{
    m_tools.push_back(std::move(draw));
}

void ViewportToolbar::Draw()
{
    const float margin = ImGui::GetStyle().ItemSpacing.x;
    const float y = (ImGui::GetWindowHeight() - ImGui::GetFrameHeight()) * 0.5f;
    ImGui::SetCursorPos(ImVec2(margin, y));
    if (m_tools.empty())
    {
        DrawPlaceholderTools();
    }
    for (const auto& tool : m_tools)
    {
        tool();
        ImGui::SameLine();
    }
    const float left = ImGui::GetCursorPosX();
    ImGui::SetCursorPos(ImVec2(std::max(left, ImGui::GetWindowWidth() - m_viewWidth - margin), y));
    ImGui::BeginGroup();
    DrawDebugView();
    ImGui::SameLine();
    DrawShow();
    ImGui::SameLine();
    DrawCameraSpeed();
    ImGui::EndGroup();
    m_viewWidth = ImGui::GetItemRectSize().x;
}

// The tools of the previous editor, in their places until Ticket E.14 adds the real ones.
void ViewportToolbar::DrawPlaceholderTools()
{
    using editorui::Icon;
    const auto button = [](const char* id, Icon icon, const char* tooltip, bool isActive = false) {
        editorui::IconButton(id, icon, tooltip, isActive);
        ImGui::SameLine();
    };
    button("##Select", Icon::Select, "Select (Q)", true);
    ImGui::BeginDisabled();
    button("##Move", Icon::Move, "Translate (W)");
    button("##Rotate", Icon::Rotate, "Rotate (E)");
    button("##Scale", Icon::Scale, "Scale (R)");
    button("##Volume", Icon::Cube, "Volume manipulation (V)");
    editorui::ToolbarSeparator();
    button("##Space", Icon::World, "Gizmo space: World");
    button("##Pivot", Icon::Pivot, "Pivot: Center");
    button("##Snap", Icon::Magnet, "Transform snapping");
    for (const char* value : {"0.5 m", "15\xC2\xB0", "0.1x"})
    {
        editorui::Button(value);
        ImGui::SameLine();
    }
    editorui::ToolbarSeparator();
    button("##Focus", Icon::Focus, "Focus selection (F)");
    ImGui::EndDisabled();
}

void ViewportToolbar::DrawDebugView()
{
    const core::ICVar* cvar = m_cvars.Find(kDebugView);
    if (cvar == nullptr)
    {
        return;
    }
    const core::CVarValue value = cvar->GetValue();
    const std::int32_t* current = std::get_if<std::int32_t>(&value);
    if (current == nullptr)
    {
        return;
    }
    const bool isKnown = *current >= 0 && static_cast<std::size_t>(*current) < kViewNames.size();
    char label[64];
    std::snprintf(label, sizeof(label), "%s###ViewMode",
                  isKnown ? kViewNames[static_cast<std::size_t>(*current)] : "?");
    if (editorui::Button(label))
    {
        ImGui::OpenPopup("##ViewModes");
    }
    ImGui::SetItemTooltip("View mode");
    if (ImGui::BeginPopup("##ViewModes"))
    {
        for (std::size_t i = 0; i < kViewNames.size(); ++i)
        {
            if (ImGui::Selectable(kViewNames[i], static_cast<std::int32_t>(i) == *current))
            {
                m_cvars.Set(kDebugView, core::CVarValue{static_cast<std::int32_t>(i)}, core::CVarLayer::Runtime);
            }
        }
        ImGui::EndPopup();
    }
}

void ViewportToolbar::DrawShow()
{
    if (editorui::Button("Show"))
    {
        ImGui::OpenPopup("##Show");
    }
    ImGui::SetItemTooltip("Viewport show flags");
    if (!ImGui::BeginPopup("##Show"))
    {
        return;
    }
    const auto toggle = [this](const char* name, std::string_view id) {
        const core::ICVar* cvar = m_cvars.Find(id);
        if (cvar == nullptr)
        {
            return;
        }
        const core::CVarValue value = cvar->GetValue();
        const bool* current = std::get_if<bool>(&value);
        if (current == nullptr)
        {
            return;
        }
        bool isOn = *current;
        if (editorui::ToggleMenuItem(name, isOn))
        {
            m_cvars.Set(id, core::CVarValue{isOn}, core::CVarLayer::Runtime);
        }
    };
    toggle("Statistics", "sys.Editor.Viewport.ShowStatistics");
    toggle("Profiler", "sys.Editor.Viewport.ShowProfiler");
    bool isOff = false;
    editorui::ToggleMenuItem("Scene Icons", isOff, nullptr, false); // Ticket E.14.
    editorui::ToggleMenuItem("Gizmos", isOff, nullptr, false);
    ImGui::EndPopup();
}

void ViewportToolbar::DrawCameraSpeed()
{
    const core::ICVar* cvar = m_cvars.Find(kSpeed);
    if (cvar == nullptr)
    {
        return;
    }
    const core::CVarValue value = cvar->GetValue();
    const float* current = std::get_if<float>(&value);
    if (current == nullptr)
    {
        return;
    }
    float speed = *current;
    char label[64];
    std::snprintf(label, sizeof(label), "Camera %.1f###CameraSpeed", static_cast<double>(speed));
    if (editorui::Button(label))
    {
        ImGui::OpenPopup("##CameraSpeeds");
    }
    ImGui::SetItemTooltip("Camera move speed");
    if (ImGui::BeginPopup("##CameraSpeeds"))
    {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
        const editorui::EditResult result = editorui::NumericField(
            "##Speed", speed,
            {.minimum = 0.01f, .maximum = 10000.0f, .step = 0.1f, .format = "%.2f", .unit = "m/s"});
        if (result.changed)
        {
            m_cvars.Set(kSpeed, core::CVarValue{speed}, core::CVarLayer::Runtime);
        }
        ImGui::EndPopup();
    }
}

} // namespace reality::editor
