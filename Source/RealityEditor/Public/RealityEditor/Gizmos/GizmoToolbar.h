#pragma once

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editorui
{
class CommandRegistry;
}

namespace reality::editor
{

class TransformGizmo;

// The left side of ViewportToolbar, as in the previous editor (SceneToolbar.cpp): tools, space, pivot, snapping with its
// three steps, and focus. Only "Volume manipulation" stays disabled, until there are volumes (Phase 9).
//
// Its commands, of the panel EditorShell::kViewportPanel: "gizmo.select" (Q), "gizmo.translate" (W), "gizmo.rotate" (E),
// "gizmo.scale" (R), and without shortcut "gizmo.space", "gizmo.pivot" and "gizmo.snap".
//
// Ownership: the application, which gives Draw to ViewportToolbar::AddTool. Everything given must outlive it.
// Threads: the Game Thread.
class GizmoToolbar
{
public:
    GizmoToolbar(TransformGizmo& gizmo, editorui::CommandRegistry& commands, core::CVarRegistry& cvars) noexcept
        : m_gizmo(gizmo)
        , m_commands(commands)
        , m_cvars(cvars)
    {
    }

    GizmoToolbar(const GizmoToolbar&) = delete;
    GizmoToolbar& operator=(const GizmoToolbar&) = delete;

    void AddCommands(); // Once.
    void Draw(); // Inside of the window of the toolbar.

private:
    TransformGizmo& m_gizmo;
    editorui::CommandRegistry& m_commands;
    core::CVarRegistry& m_cvars;
};

} // namespace reality::editor
