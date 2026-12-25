#pragma once

#include <cstdint>

namespace reality::editor
{

// A part of the gizmo that can be taken.
struct GizmoHandle
{
    enum class Kind : std::uint8_t
    {
        None,
        Axis, // An arrow, a ring or a cube, of the axis m_axis.
        Plane, // The one that is perpendicular to m_axis.
        Uniform, // Scale: the center.
        View, // Translate: the center, in the plane of the screen. Rotate: the outer ring, around the view.
    };

    Kind m_kind = Kind::None;
    std::uint8_t m_axis = 0; // 0: X, 1: Y, 2: Z. Only for Axis and Plane.

    explicit operator bool() const noexcept { return m_kind != Kind::None; }
    friend bool operator==(const GizmoHandle&, const GizmoHandle&) noexcept = default;
};

} // namespace reality::editor
