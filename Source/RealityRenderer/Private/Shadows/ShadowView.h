#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

namespace reality::renderer
{

// The cascades in the graph of a frame, for whoever reads them: ShadowMaskPass, ForwardPass and, later, the volumetric fog.
// Always valid, also without shadows: then the count of cascades is 0 and the textures are of 1x1.
struct ShadowView
{
    nvrhi::IBuffer* constants = nullptr; // Volatile, ShadowConstants. Not in the graph. Already written.
    // Texture2DArray<float>, those of ShadowMaps. The shaders read both, see ShadowMapPair.
    rendercore::RdgTextureId fixedMaps = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId composedMaps = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId ceilings = rendercore::RdgTextureId::Invalid; // Texture2DArray<float4>, see ShadowCeilingPass.

    bool hasShadows = false; // Otherwise ShadowConstants::cascadeCount is 0 and the maps have nothing.

    bool IsValid() const noexcept
    {
        return constants != nullptr && fixedMaps != rendercore::RdgTextureId::Invalid
            && composedMaps != rendercore::RdgTextureId::Invalid
            && ceilings != rendercore::RdgTextureId::Invalid;
    }
};

} // namespace reality::renderer
