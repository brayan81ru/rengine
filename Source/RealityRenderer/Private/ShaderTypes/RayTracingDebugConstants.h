#pragma once

#include <cstdint>

namespace reality::renderer
{

// Push constants of Shaders/RayTracing/PrimaryRays.hlsl, for both of its passes.
struct RayTracingDebugConstants
{
    std::uint32_t view = 0; // SceneDebugView.
    std::uint32_t isOutputSrgb = 0; // As in DebugViewConstants.
    float receiverError = 0.0f; // RayTracingView::receiverError.
    // Width of the cone of a pixel for each meter of distance: 2 / (projection[1][1] * height). For the mip of the textures.
    float coneSpread = 0.0f;
};

static_assert(sizeof(RayTracingDebugConstants) == 16);

} // namespace reality::renderer
