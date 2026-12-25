#pragma once

#include <RealityCore/Math/Glm.h>

#include <array>

namespace reality::editor
{

// What a drag has done since it started, in the world and already snapped. Only the part of its tool changes.
struct GizmoDelta
{
    glm::dvec3 m_translation{0.0}; // Meters.
    glm::dvec3 m_axis{0.0, 1.0, 0.0}; // Of the rotation, normalized.
    double m_angle = 0.0; // Degrees, with the sign of the right hand. More than one turn is allowed.
    glm::dvec3 m_scale{1.0}; // Factors of the X, Y and Z handles. Never 0.
    // Of the gizmo: the offsets to the pivot grow along them.
    std::array<glm::dvec3, 3> m_scaleAxes{glm::dvec3{1.0, 0.0, 0.0}, glm::dvec3{0.0, 1.0, 0.0},
                                          glm::dvec3{0.0, 0.0, 1.0}};
    // false: each factor is of the same local axis of every entity. true: of an axis of the world, see
    // GizmoMath::GetLocalScale.
    bool m_isWorldScale = false;
};

} // namespace reality::editor
