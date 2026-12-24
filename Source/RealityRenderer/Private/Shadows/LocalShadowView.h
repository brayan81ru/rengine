#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <cstdint>
#include <span>

namespace reality::renderer
{

// The shadows of the point and spot lights in the graph of a frame, for whoever shades with them: LightingPass, ForwardPass
// and, later, the volumetric fog. Always valid, also without shadows: then no light has one, and the resources have the
// smallest size. The filter and the bias are in the constants of ShadowView.
struct LocalShadowView
{
    static constexpr std::uint32_t kNoShadow = 0xFFFFFFFF;

    rendercore::RdgTextureId atlas = rendercore::RdgTextureId::Invalid; // Texture2DArray<float>, of ShadowAtlas.
    rendercore::RdgTextureId ceilings = rendercore::RdgTextureId::Invalid; // Texture2DArray<float4>, see ShadowCeilingPass.
    rendercore::RdgBufferId lights = rendercore::RdgBufferId::Invalid; // LocalShadowData.
    rendercore::RdgBufferId faces = rendercore::RdgBufferId::Invalid; // LocalShadowFaceData.

    // By place in SceneProxy::punctualLights: the element of lights, or kNoShadow. PunctualLightList copies it to
    // PunctualLightData::shadow. Of LocalShadows, valid until its next AddPasses.
    std::span<const std::uint32_t> shadowOfLight;

    bool IsValid() const noexcept
    {
        return atlas != rendercore::RdgTextureId::Invalid && ceilings != rendercore::RdgTextureId::Invalid
            && lights != rendercore::RdgBufferId::Invalid && faces != rendercore::RdgBufferId::Invalid;
    }
};

} // namespace reality::renderer
