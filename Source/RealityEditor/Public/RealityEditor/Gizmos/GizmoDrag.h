#pragma once

#include <RealityEditor/Gizmos/GizmoDelta.h>
#include <RealityEditor/Gizmos/GizmoFrame.h>
#include <RealityEditor/Gizmos/GizmoHandle.h>
#include <RealityEditor/Gizmos/GizmoSettings.h>

#include <imgui.h>

namespace reality::editor
{

class ViewportProjection;

// A drag of a part of the gizmo, from the press to the release: turns the mouse into a GizmoDelta. It measures from the
// start, never from the previous frame, so nothing accumulates, and the frame of the gizmo stays the one of the start.
//
// It knows neither entities nor input: for tests too.
class GizmoDrag
{
public:
    // handle: not None (asserted).
    GizmoDrag(const ViewportProjection& projection, const GizmoFrame& frame, GizmoHandle handle, GizmoTool tool,
              const ImVec2& mouse) noexcept;

    // Where the ray gives no answer, such as looking along the axis, the previous one stays.
    const GizmoDelta& Update(const ViewportProjection& projection, const GizmoSettings& settings,
                             const ImVec2& mouse) noexcept;

    const GizmoDelta& GetDelta() const noexcept { return m_delta; }
    const GizmoFrame& GetFrame() const noexcept { return m_frame; }
    GizmoHandle GetHandle() const noexcept { return m_handle; }
    GizmoTool GetTool() const noexcept { return m_tool; }

    // Where the drag started, in the axis or plane of the handle; not finite if the ray gave no answer. To draw the trail.
    const glm::dvec3& GetStartPoint() const noexcept { return m_startPoint; }

private:
    GizmoFrame m_frame;
    GizmoHandle m_handle;
    GizmoTool m_tool;
    ImVec2 m_startMouse;
    glm::dvec3 m_startPoint{0.0}; // In the axis or in the plane of the handle.
    glm::dvec3 m_viewAxis{0.0, 0.0, 1.0}; // Of the start, for the handles of the view.
    double m_lastAngle = 0.0; // Of the mouse, to count the turns.
    double m_totalAngle = 0.0; // Before the snapping.
    GizmoDelta m_delta;
};

} // namespace reality::editor
