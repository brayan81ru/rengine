#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// A directional light in the GPU: DirectionalLightData of Shaders/Lighting/Lighting.hlsli, part of LightingConstants.
struct DirectionalLightData
{
    glm::vec3 toLight{0.0f, 1.0f, 0.0f}; // Normalized: the opposite of DirectionalLightProxy::direction.
    float cosAngularRadius = 1.0f;
    // color * illuminance * exposure: with a BRDF in 1/sr, it gives luminance with the exposure.
    glm::vec3 illuminance{0.0f};
    float sinAngularRadius = 0.0f;
};

} // namespace reality::renderer
