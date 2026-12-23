#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A cascade in the GPU: ShadowCascadeData of Shaders/Shadows/ShadowConstants.hlsli, part of ShadowConstants. See
// ViewConstants. CascadeLayout::MakeData fills it.
//
// With p in the axes of the light, relative to the camera, in meters:
//   texel.x = (p.x - center.x) / texelSize + resolution / 2
//   texel.y = (center.y - p.y) / texelSize + resolution / 2
//   depth   = p.z * depthScale + depthOffset
// The center of the texel (i, j) is at (i + 0.5, j + 0.5).
struct ShadowCascadeData
{
    glm::vec3 center{0.0f};
    float radius = 0.0f; // CascadeShape::radius: from the camera, not from the center.
    float texelSize = 1.0f; // Meters.
    float depthScale = 1.0f; // 1 / meters. Positive: depth is reversed, and 1 is nearest to the light.
    float depthOffset = 0.0f;
    std::uint32_t slice = 0; // Of the texture, see ShadowMaps.
};

static_assert(sizeof(ShadowCascadeData) == 32);

} // namespace reality::renderer
