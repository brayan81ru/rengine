#include <RealityEditor/Gizmos/GizmoToolbar.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Gizmos/TransformGizmo.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <span>
#include <string_view>
#include <variant>

namespace reality::editor
{
namespace
{

constexpr std::string_view kSnap = "sys.Editor.Gizmo.Snap";

constexpr float kTranslationSteps[] = {0.1f, 0.25f, 0.5f, 1.0f, 5.0f, 10.0f};
constexpr float kRotationSteps[] = {5.0f, 10.0f, 15.0f, 30.0f, 45.0f, 90.0f};
constexpr float kScaleSteps[] = {0.05f, 0.1f, 0.25f, 0.5f, 1.0f};

template <class T>
T ReadCVar(const core::CVarRegistry& cvars, std::string_view id, T fallback)
{
    if (const core::ICVar* const cvar = cvars.Find(id))
    {
        const core::CVarValue value = cvar->GetValue();
        if (const T* const current = std::get_if<T>(&value))
        {
            return *current;
        }
    }
    return fallback;
}

// A shared backdrop behind buttons that belong together, as in the previous editor.
void ToolGroup(int count)
{
    const float size = ImGui::GetFrameHeight();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = static_cast<float>(count) * size + static_cast<float>(count - 1) * ImGui::GetStyle().ItemSpacing.x;
    ImVec4 background = editorui::EditorTheme::Get().GetPalette().panelAltBg;
    background.w *= 0.65f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(start.x - 3.0f, start.y - 2.0f),
                                              ImVec2(start.x + width + 3.0f, start.y + size + 2.0f),
                                              ImGui::GetColorU32(background), 4.0f);
}

void SnapCombo(core::CVarRegistry& cvars, const char* id, const char* tooltip, std::string_view cvar,
               std::span<const float> presets, const char* suffix)
{
    const float value = ReadCVar(cvars, cvar, 0.0f);
    char label[64];
    std::snprintf(label, sizeof(label), "%g%s###%s", static_cast<double>(value), suffix, id);
    if (editorui::Button(label))
    {
        ImGui::OpenPopup(id);
    }
    ImGui::SetItemTooltip("%s", tooltip);
    if (!ImGui::BeginPopup(id))
    {
        return;
    }
    for (const float preset : presets)
    {
        std::snprintf(label, sizeof(label), "%g%s", static_cast<double>(preset), suffix);
        if (ImGui::Selectable(label, preset == value))
        {
            static_cast<void>(cvars.Set(cvar, core::CVarValue{preset}, core::CVarLayer::Runtime));
        }
    }
    ImGui::EndPopup();
}

} // namespace

void GizmoToolbar::AddCommands()
{
    const auto add = [this](const char* id, const char* label, editorui::Icon icon, ImGuiKeyChord shortcut,
                            std::function<void()> execute, std::function<bool()> isChecked) {
        m_commands.Add({.id = id,
                        .label = label,
                        .icon = icon,
                        .shortcut = shortcut,
                        .panel = EditorShell::kViewportPanel,
                        .execute = std::move(execute),
                        .isChecked = std::move(isChecked)});
    };
    const auto addTool = [this, &add](const char* id, const char* label, editorui::Icon icon, ImGuiKeyChord shortcut,
                                      GizmoTool tool) {
        add(id, label, icon, shortcut, [this, tool] {
            // During a drag it waits for its end.
            if (!m_gizmo.IsDragging())
            {
                m_gizmo.GetSettings().tool = tool;
            }
        }, [this, tool] { return m_gizmo.GetSettings().tool == tool; });
    };
    using editorui::Icon;
    addTool("gizmo.select", "Select", Icon::Select, ImGuiKey_Q, GizmoTool::Select);
    addTool("gizmo.translate", "Translate", Icon::Move, ImGuiKey_W, GizmoTool::Translate);
    addTool("gizmo.rotate", "Rotate", Icon::Rotate, ImGuiKey_E, GizmoTool::Rotate);
    addTool("gizmo.scale", "Scale", Icon::Scale, ImGuiKey_R, GizmoTool::Scale);
    add("gizmo.space", "Gizmo Space: Local", Icon::Local, ImGuiKey_None, [this] {
        if (!m_gizmo.IsDragging())
        {
            GizmoSpace& space = m_gizmo.GetSettings().space;
            space = space == GizmoSpace::World ? GizmoSpace::Local : GizmoSpace::World;
        }
    }, [this] { return m_gizmo.GetSettings().space == GizmoSpace::Local; });
    add("gizmo.pivot", "Pivot: Individual", Icon::Pivot, ImGuiKey_None, [this] {
        if (!m_gizmo.IsDragging())
        {
            GizmoPivot& pivot = m_gizmo.GetSettings().pivot;
            pivot = pivot == GizmoPivot::Center ? GizmoPivot::Individual : GizmoPivot::Center;
        }
    }, [this] { return m_gizmo.GetSettings().pivot == GizmoPivot::Individual; });
    add("gizmo.snap", "Transform Snapping", Icon::Magnet, ImGuiKey_None, [this] {
        static_cast<void>(m_cvars.Set(kSnap, core::CVarValue{!ReadCVar(m_cvars, kSnap, false)},
                                      core::CVarLayer::Runtime));
    }, [this] { return ReadCVar(m_cvars, kSnap, false); });
}

void GizmoToolbar::Draw()
{
    using editorui::Icon;
    const GizmoSettings& settings = m_gizmo.GetSettings();
    const auto button = [this](const char* id, Icon icon, const char* tooltip, const char* command, bool isActive) {
        if (editorui::IconButton(id, icon, tooltip, isActive))
        {
            static_cast<void>(m_commands.Execute(command));
        }
        ImGui::SameLine();
    };

    ToolGroup(5);
    button("##Select", Icon::Select, "Select (Q)", "gizmo.select", settings.tool == GizmoTool::Select);
    button("##Move", Icon::Move, "Translate (W)", "gizmo.translate", settings.tool == GizmoTool::Translate);
    button("##Rotate", Icon::Rotate, "Rotate (E)", "gizmo.rotate", settings.tool == GizmoTool::Rotate);
    button("##Scale", Icon::Scale, "Scale (R)", "gizmo.scale", settings.tool == GizmoTool::Scale);
    ImGui::BeginDisabled(); // There are no volumes yet (Phase 9).
    button("##Volume", Icon::Cube, "Volume manipulation (V)", "gizmo.volume", false);
    ImGui::EndDisabled();
    editorui::ToolbarSeparator();

    ToolGroup(3);
    const bool isLocal = settings.space == GizmoSpace::Local;
    button("##Space", isLocal ? Icon::Local : Icon::World, isLocal ? "Gizmo space: Local" : "Gizmo space: World",
           "gizmo.space", false);
    const bool isCenter = settings.pivot == GizmoPivot::Center;
    button("##Pivot", Icon::Pivot, isCenter ? "Pivot: Center" : "Pivot: Individual", "gizmo.pivot", !isCenter);
    button("##Snap", Icon::Magnet, "Transform snapping", "gizmo.snap", ReadCVar(m_cvars, kSnap, false));
    SnapCombo(m_cvars, "TranslationSnap", "Move snap step", "sys.Editor.Gizmo.TranslationSnap", kTranslationSteps,
              " m");
    ImGui::SameLine(0.0f, 2.0f);
    SnapCombo(m_cvars, "RotationSnap", "Rotation snap step", "sys.Editor.Gizmo.RotationSnap", kRotationSteps,
              "\xC2\xB0");
    ImGui::SameLine(0.0f, 2.0f);
    SnapCombo(m_cvars, "ScaleSnap", "Scale snap step", "sys.Editor.Gizmo.ScaleSnap", kScaleSteps, "x");
    editorui::ToolbarSeparator();

    ImGui::BeginDisabled(!m_commands.IsEnabled("view.focus"));
    if (editorui::IconButton("##Focus", Icon::Focus, "Focus selection (F)"))
    {
        static_cast<void>(m_commands.Execute("view.focus"));
    }
    ImGui::EndDisabled();
}

} // namespace reality::editor
