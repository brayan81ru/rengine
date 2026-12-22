#pragma once

#include <cstdint>

namespace reality::renderer
{

// PrefilterConstants of Shaders/Environment/Prefilter.hlsl, push constants of all its entry points. See ViewConstants.
struct PrefilterConstants
{
    std::uint32_t outputSize = 1; // Texels per side of a face of the mip that is written.
    std::uint32_t sampleCount = 1; // For each texel.
    float roughness = 0.0f; // Perceptual, of the mip that is written.
    float sourceLod = 0.0f; // Mip to read, where there is only one.
    std::uint32_t sourceSize = 1; // Texels per side of a face of the mip 0 of the source.
    std::uint32_t sourceTexture = 0; // rhi::BindlessTextureIndex of the equirectangular texture. Not 0 where it is used.
};

} // namespace reality::renderer
