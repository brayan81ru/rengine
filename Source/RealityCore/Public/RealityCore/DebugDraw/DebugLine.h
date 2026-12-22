#pragma once

#include <RealityCore/DebugDraw/DebugStyle.h>
#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// A segment in world space, with round ends. See IDebugDraw.
struct DebugLine
{
    glm::dvec3 m_start{0.0};
    glm::dvec3 m_end{0.0};
    DebugStyle m_style{};
};

} // namespace reality::core
