#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A point or spot light in the GPU: PunctualLightData of Shaders/Lighting/PunctualLight.hlsli, an element of a
// structured buffer. Ticket 7.6. See PunctualLightProxy and PunctualLightList.
struct PunctualLightData
{
    glm::vec3 position{0.0f}; // Relative to the camera.
    float inverseSquaredRange = 0.0f; // 1 / range^2.
    // color * intensity * exposure: divided by the squared distance, it is illuminance with the exposure.
    glm::vec3 intensity{0.0f};
    float range = 0.0f; // Meters.

    glm::vec3 direction{0.0f, -1.0f, 0.0f}; // In which a spot looks, normalized.
    float angleScale = 0.0f; // saturate(dot(direction, -toLight) * angleScale + angleOffset)^2. A point light: 0 and 1.
    float angleOffset = 1.0f;
    // Of the half angle of the cone, to reject cells of the grid. A point light: -1 and 0.
    float cosOuterAngle = -1.0f;
    float sinOuterAngle = 0.0f;
    std::uint32_t shadow = 0xFFFFFFFF; // Of LocalShadowData, or LocalShadowView::kNoShadow.
};

static_assert(sizeof(PunctualLightData) == 64);

} // namespace reality::renderer
