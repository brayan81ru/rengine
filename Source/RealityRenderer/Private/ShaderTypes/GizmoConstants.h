#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// GizmoConstants of Shaders/Gizmos/Gizmo.hlsli, push constants of its two shaders. See ViewConstants.
struct GizmoConstants
{
    glm::vec2 outputExtent{1.0f}; // Pixels. While the window changes, not the extent of ViewConstants.
    float occludedOpacity = 0.25f; // r.DebugDraw.OccludedOpacity.
    float depthBias = 0.002f; // r.DebugDraw.DepthBias.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

static_assert(sizeof(GizmoConstants) == 20);

} // namespace reality::renderer
