#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A core::DebugLine: GizmoLineData of Shaders/Gizmos/GizmoLine.hlsl, an element of a structured buffer. See
// ViewConstants.
struct GizmoLineData
{
    glm::vec3 start{0.0f}; // Relative to the camera.
    float thickness = 1.0f; // Pixels of the output. Positive.
    glm::vec3 end{0.0f};
    std::uint32_t depthMode = 0; // core::DebugDepthMode.
    glm::vec4 color{1.0f}; // Linear, not premultiplied.
};

static_assert(sizeof(GizmoLineData) == 48);

} // namespace reality::renderer
