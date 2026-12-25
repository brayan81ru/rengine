#pragma once

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEditor/Gizmos/GizmoDrag.h>
#include <RealityEditor/Gizmos/GizmoSettings.h>
#include <RealityEditor/Viewport/IViewportTool.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <optional>
#include <vector>

namespace reality::editor
{

class SceneEditState;

// Moves, turns and scales the selection with the mouse. It writes the property "Local" of the transform of each entity with
// PropertyEditSession: a drag is one step of undo, and Escape or an interruption put everything back.
//
// An entity that hangs from another selected one moves with it, and is not a target of its own.
//
// CVar sys.Editor.Viewport.ShowGizmos: defaults to true.
//
// Ownership: the application, which gives it to SceneViewport as the first tool. The state must outlive it.
// Threads: the Game Thread.
class TransformGizmo final : public IViewportTool
{
public:
    explicit TransformGizmo(SceneEditState& state) noexcept
        : m_state(state)
    {
    }

    // The tool, the space and the pivot, which commands and the toolbar change. During a drag they wait for its end.
    GizmoSettings& GetSettings() noexcept { return m_settings; }

    bool Update(const ViewportToolFrame& frame) override;

    bool IsDragging() const noexcept { return m_drag.has_value(); }

private:
    struct Target
    {
        engine::SceneEntityId entity{};
        core::WorldTransform startLocal{};
        core::WorldTransform parentWorld{}; // The identity without parent.
        glm::dvec3 pivot{0.0};
    };

    std::vector<Target> CollectTargets() const;
    std::optional<GizmoFrame> MakeFrame(const std::vector<Target>& targets) const;
    void Start(const ViewportToolFrame& frame, const GizmoFrame& gizmo, GizmoHandle handle);
    void Apply();

    SceneEditState& m_state;
    GizmoSettings m_settings;
    std::optional<GizmoDrag> m_drag;
    std::vector<Target> m_targets; // Of the drag.
};

} // namespace reality::editor
