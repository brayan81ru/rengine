#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::editor
{

// A half line in the world, in double. See ViewportProjection::GetRay.
struct ViewportRay
{
    glm::dvec3 m_origin{0.0};
    glm::dvec3 m_direction{0.0, 0.0, -1.0}; // Normalized.
};

} // namespace reality::editor
