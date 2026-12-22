#pragma once

#include <RealityCore/Math/Glm.h>

#include <cmath>

namespace reality::core
{

// Debug draw ignores coordinates that are not finite, see IDebugDraw.
inline bool IsFinite(const glm::dvec3& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

} // namespace reality::core
