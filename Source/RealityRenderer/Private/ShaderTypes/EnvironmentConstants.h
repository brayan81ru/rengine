#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The environment of a frame: EnvironmentConstants of Shaders/Environment/Environment.hlsli, a constant buffer. See
// ViewConstants. The color, the intensity and the rotation are applied when it is used, so that changing them does not
// filter the maps again.
struct EnvironmentConstants
{
    // color * intensity * exposure of the EnvironmentProxy. Zero: there is no environment.
    glm::vec3 luminance{0.0f};

    // Last mip of the specular map, for lod = specularMaxLod * r * (2 - r), with r the perceptual roughness.
    float specularMaxLod = 0.0f;

    // Cosine and sine of EnvironmentProxy::rotation. Directions are turned the opposite way before reading any map.
    glm::vec2 rotation{1.0f, 0.0f};

    std::uint32_t skyTexture = 0; // rhi::BindlessTextureIndex, equirectangular. 0: a texel of 1 everywhere.
};

} // namespace reality::renderer
