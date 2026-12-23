#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The shadow of a point or spot light in the GPU: LocalShadowData of Shaders/Shadows/LocalShadows.hlsli, an element of a
// structured buffer. PunctualLightData::shadow is its place. LocalShadowLayout::MakeData fills it.
//
// With d = p - position, in the space relative to the camera, and right, up and forward those of the face that sees p, see
// LocalShadowShape::faceCount:
//   z     = dot(d, forward)
//   texel = center + focal * float2(dot(d, right), -dot(d, up)) / z       (LocalShadowFaceData)
//   depth = depthScale / z + depthOffset
//
// The penumbra of a caster at b is sourceRadius * (1 / b - 1 / z) * focal texels, which is linear in the depth. Off the axis,
// the sphere of the source is seen in that plane as an ellipse, longer by length(d) / z away from the center of the tile.
struct LocalShadowData
{
    glm::vec3 position{0.0f}; // Of the map that was drawn, which may be behind the light. Relative to the camera.
    float depthScale = 1.0f; // near * range / (range - near). Positive: depth is reversed.
    glm::vec3 right{1.0f, 0.0f, 0.0f}; // LocalShadowShape.
    float depthOffset = 0.0f; // -near / (range - near).
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    float sourceRadius = 0.0f; // Meters. The one of this frame.
    glm::vec3 forward{0.0f, 0.0f, -1.0f};
    float strength = 1.0f; // visibility = lerp(1, visibility, strength). LocalShadowEntry.

    std::uint32_t faceCount = 0; // 0: its map is not ready, and the light gives no light.
    std::uint32_t firstFace = 0; // Of LocalShadowFaceData.
    std::uint32_t firstPreviousFace = 0; // Of the map that is being replaced. Not read with a blend of 0.
    float previousBlend = 0.0f;

    // From 0 to 1 when the map was late: visibility is multiplied by it, before strength.
    float readiness = 1.0f;
    float reserved0 = 0.0f;
    float reserved1 = 0.0f;
    float reserved2 = 0.0f;
};

static_assert(sizeof(LocalShadowData) == 96);

} // namespace reality::renderer
