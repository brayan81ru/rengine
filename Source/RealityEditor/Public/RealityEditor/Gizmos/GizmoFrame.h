#pragma once

#include <RealityCore/Math/Glm.h>

#include <array>

namespace reality::editor
{

// Where the gizmo is, in the world.
struct GizmoFrame
{
    glm::dvec3 m_origin{0.0};
    // Unit vectors, perpendicular to each other.
    std::array<glm::dvec3, 3> m_axes{glm::dvec3{1.0, 0.0, 0.0}, glm::dvec3{0.0, 1.0, 0.0}, glm::dvec3{0.0, 0.0, 1.0}};
    bool m_isWorld = false; // The axes are those of the world: see GizmoDelta::m_isWorldScale.
};

} // namespace reality::editor
