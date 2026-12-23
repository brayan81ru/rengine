#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;
struct TexelRect;

// The ceiling of a shadow map: for each tile of kTileTexels, what is nearest to the light in it. The four tiles around a
// point have all the texels up to half of a tile from it, so with one read PCSS knows that there is nothing high enough to
// cast a wide penumbra there, and does not look for it. It is most of the image. See Shaders/Shadows/ShadowFilter.hlsli.
//
// The idea is the one of the hierarchical shadow maps of Guennebaud, Barthe and Paulin, "Real-time Soft Shadow Mapping by
// Backprojection", EGSR 2006, with one level.
//
// Ownership: CascadedShadows and LocalShadows, one each. Threads: the Render Thread.
class ShadowCeilingPass
{
public:
    static constexpr nvrhi::Format kFormat = nvrhi::Format::R32_FLOAT;
    static constexpr std::uint32_t kTileTexels = 64; // SHADOW_CEILING_TILE of the shaders. Divides every resolution.

    // nullptr, with the reason logged, if something could not be created. It blocks until the pipeline is ready.
    static std::unique_ptr<ShadowCeilingPass> Create(const RendererContext& context);

    ShadowCeilingPass(const ShadowCeilingPass&) = delete;
    ShadowCeilingPass& operator=(const ShadowCeilingPass&) = delete;

    // After whoever draws that slice of maps. The tiles that touch the rectangles are computed again, and the others stay.
    // ceilings: a texture of kFormat, whose slices have resolution / kTileTexels texels of side. The rectangles are copied, and
    // those that are empty do nothing.
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId maps, std::uint32_t mapSlice,
                 rendercore::RdgTextureId ceilings, std::uint32_t ceilingSlice, std::span<const TexelRect> rects,
                 std::uint32_t resolution);

private:
    explicit ShadowCeilingPass(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    nvrhi::SamplerHandle m_pointClamp;
    nvrhi::BindingLayoutHandle m_layout;
    rendercore::ComputePipelineId m_pipeline = rendercore::ComputePipelineId::Invalid;
};

} // namespace reality::renderer
