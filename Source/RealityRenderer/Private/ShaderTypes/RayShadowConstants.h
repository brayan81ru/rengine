#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The push constants of the passes of RayTracedShadows: RayShadowConstants of Shaders/RayTracing/Shadows/RayShadow.hlsli.
struct RayShadowConstants
{
    glm::vec3 toLight{0.0f, 1.0f, 0.0f}; // World space, normalized.
    float tanAngularRadius = 0.0f; // Of the disc of the light.
    float receiverError = 0.0f; // RayTracingView::receiverError.
    float coneSpread = 0.0f; // Width of a pixel: meters for each meter of distance to the camera.
    float maxFilterRadius = 0.0f; // Pixels, of the longest side of the blur.
    float maxHistory = 1.0f; // Frames that are mixed, at most.
    float clampScale = 0.0f; // How far from what the rays say what is kept may be, in deviations.
    std::uint32_t frame = 0; // Which point of the sequence.
    std::uint32_t hasHistory = 0;
    std::uint32_t iteration = 0; // Of the filter.
    float nearPlane = 0.0f; // ViewConstants::nearPlane.
};

} // namespace reality::renderer
