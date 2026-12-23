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
    rendercore::RdgTextureId maps = rendercore::RdgTextureId::Invalid; // Texture2DArray<float>.
    rendercore::RdgTextureId ceilings = rendercore::RdgTextureId::Invalid; // Texture2DArray<float>, see ShadowCeilingPass.

    bool hasShadows = false; // Otherwise ShadowConstants::cascadeCount is 0 and maps has nothing.

    bool IsValid() const noexcept
    {
        return constants != nullptr && maps != rendercore::RdgTextureId::Invalid
            && ceilings != rendercore::RdgTextureId::Invalid;
    }
};

} // namespace reality::renderer
