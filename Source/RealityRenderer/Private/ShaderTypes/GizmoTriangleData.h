#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A core::DebugTriangle: GizmoTriangleData of Shaders/Gizmos/GizmoTriangle.hlsl, an element of a structured buffer.
// See ViewConstants.
struct GizmoTriangleData
{
    glm::vec3 a{0.0f}; // Relative to the camera, as b and c.
    std::uint32_t depthMode = 0; // core::DebugDepthMode.
    glm::vec3 b{0.0f};
    std::uint32_t reserved0 = 0;
    glm::vec3 c{0.0f};
    std::uint32_t reserved1 = 0;
    glm::vec4 color{1.0f}; // Linear, not premultiplied.
};

static_assert(sizeof(GizmoTriangleData) == 64);

} // namespace reality::renderer
