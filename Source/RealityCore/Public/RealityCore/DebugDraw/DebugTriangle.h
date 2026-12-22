#pragma once

#include <RealityCore/DebugDraw/DebugStyle.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// A filled triangle in world space, of a flat color and visible from both sides. The thickness is ignored. See
// IDebugDraw.
struct DebugTriangle
{
    glm::dvec3 m_a{0.0};
    glm::dvec3 m_b{0.0};
    glm::dvec3 m_c{0.0};
    DebugStyle m_style{};
};

} // namespace reality::core
