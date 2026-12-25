#pragma once

#include <RealityEditor/Gizmos/GizmoFrame.h>
#include <RealityEditor/Gizmos/GizmoHandle.h>
#include <RealityEditor/Gizmos/GizmoTool.h>

#include <imgui.h>

#include <array>
#include <vector>

namespace reality::editor
{

class ViewportProjection;

// The gizmo projected on the screen: what is drawn and what the mouse meets are the same points. The shapes and the sizes
// are those of the previous editor (TransformGizmoInternal.h), with the scale of the theme.
//
// Of one frame. Without a context of Dear ImGui: for tests too.
class GizmoGeometry
{
public:
    struct Axis
    {
        ImVec2 end{};
        bool isVisible = false; // Not while it almost points to the camera.
    };

    // Only the points that look to the camera; where one was cut, isStart begins another piece.
    struct RingPoint
    {
        ImVec2 position{};
        bool isStart = false;
    };

    // scale: of the interface. Nothing is visible if the origin is behind the camera.
    GizmoGeometry(const ViewportProjection& projection, const GizmoFrame& frame, GizmoTool tool, float scale);

    bool IsVisible() const noexcept { return m_isVisible; }

    // What is under the mouse: the center first, then the planes, and then the nearest axis or ring.
    GizmoHandle HitTest(const ImVec2& mouse) const noexcept;

    GizmoTool GetTool() const noexcept { return m_tool; }
    float GetScale() const noexcept { return m_scale; }
    const ImVec2& GetOrigin() const noexcept { return m_origin; }
    const std::array<Axis, 3>& GetAxes() const noexcept { return m_axes; }

    // Rotate: X, Y, Z and the one of the view.
    const std::array<std::vector<RingPoint>, 4>& GetRings() const noexcept { return m_rings; }

    // Translate and scale: the four corners of each plane, or nothing if it is seen from its side.
    const std::array<std::vector<ImVec2>, 3>& GetPlanes() const noexcept { return m_planes; }

private:
    GizmoTool m_tool;
    float m_scale;
    bool m_isVisible = false;
    ImVec2 m_origin;
    std::array<Axis, 3> m_axes;
    std::array<std::vector<RingPoint>, 4> m_rings;
    std::array<std::vector<ImVec2>, 3> m_planes;
};

} // namespace reality::editor
