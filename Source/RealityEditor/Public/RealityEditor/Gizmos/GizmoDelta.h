#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::editor
{

// What a drag has done since it started, in the world and already snapped. Only the part of its tool changes.
struct GizmoDelta
{
    glm::dvec3 m_translation{0.0}; // Meters.
    glm::dvec3 m_axis{0.0, 1.0, 0.0}; // Of the rotation, normalized.
    double m_angle = 0.0; // Degrees, with the sign of the right hand. More than one turn is allowed.
    glm::dvec3 m_scale{1.0}; // Along the axes of each entity. Never 0.
};

} // namespace reality::editor
