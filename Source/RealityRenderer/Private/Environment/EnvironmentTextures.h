#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

namespace reality::renderer
{

// The filtered environment, in the graph of a frame. Without color, intensity, exposure nor rotation: those are in
// EnvironmentConstants. See EnvironmentMaps.
struct EnvironmentTextures
{
    // Cube of radiance filtered with the lobe of GGX, for N = V = R, with more roughness in each mip.
    rendercore::RdgTextureId specular = rendercore::RdgTextureId::Invalid;

    // StructuredBuffer<float4> with the kIrradianceCoefficientCount of EnvironmentMaps, in rgb.
    rendercore::RdgBufferId irradiance = rendercore::RdgBufferId::Invalid;
};

} // namespace reality::renderer
