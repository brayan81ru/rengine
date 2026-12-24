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

// The ceiling and the floor of a shadow map: for each tile, the plane that best fits its depths, and the highest and the
// lowest of them over that plane. The first level has tiles of kTileTexels, and each one of the others, a mip of the texture,
// of twice as much. With a few reads PCSS knows that nothing hides the light in a point, that everything does, or that no
// penumbra is wide there, and does not look for it. It is most of the image. See GetCasterBounds of
// Shaders/Shadows/ShadowFilter.hlsli.
//
// The idea is the one of the hierarchical shadow maps of Guennebaud, Barthe and Paulin, "Real-time Soft Shadow Mapping by
// Backprojection", EGSR 2006, with a plane in place of a constant depth: so the bounds are as tight on a surface that the
// light grazes as on one that it faces.
//
// Ownership: CascadedShadows and LocalShadows, one each. Threads: the Render Thread.
class ShadowCeilingPass
{
public:
    static constexpr nvrhi::Format kFormat = nvrhi::Format::RGBA32_FLOAT; // Slope for each texel, highest and lowest.
    static constexpr std::uint32_t kTileTexels = 8; // SHADOW_CEILING_TILE of the shaders, of the first level.
    static constexpr std::uint32_t kLevels = 4; // SHADOW_CEILING_LEVELS. Mips of the texture, each one with twice the side.
    static constexpr std::uint32_t kLastTileTexels = kTileTexels << (kLevels - 1); // Divides every resolution.

    // nullptr, with the reason logged, if something could not be created. It blocks until the pipeline is ready.
    static std::unique_ptr<ShadowCeilingPass> Create(const RendererContext& context);

    ShadowCeilingPass(const ShadowCeilingPass&) = delete;
    ShadowCeilingPass& operator=(const ShadowCeilingPass&) = delete;

    // After whoever draws that slice of maps. The tiles that touch the rectangles are computed again, and the others stay.
    // ceilings: a texture of kFormat with kLevels mips, whose slices have resolution / kTileTexels texels of side. The
    // rectangles are copied, and those that are empty do nothing.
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
