// The curve of a wire, the same for the drawing and for what is under the cursor.
#pragma once

#include <RealityCore/Math/Glm.h>

#include <algorithm>
#include <cmath>

namespace reality::editor
{

// How far the two inner points of the Bezier curve are from its ends, horizontally.
inline float GetWireControlOffset(const glm::vec2& from, const glm::vec2& to, float zoom = 1.0f) noexcept
{
    return std::max(44.0f * zoom, std::abs(to.x - from.x) * 0.45f);
}

} // namespace reality::editor
