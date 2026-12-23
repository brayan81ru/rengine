#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;

// The maps of the cascades, which live from frame to frame: two arrays of D32 with a slice for each cascade, the one with
// what does not move and the composed one, with everything. Two textures and not one, because each of them is one
// allocation and many devices limit it to 2 GiB: see ShadowTextureFactory. ShadowCascadeData::slice counts first those of the
// fixed one and then those of the composed one, and ShadowMapPair of the shaders chooses. The graph follows each slice on its
// own.
//
// Memory: 2 * count * resolution^2 * 4 bytes: with four cascades, 32 MiB with 1024, 128 with 2048, 512 with 4096 and
// 2048 with 8192.
//
// With them go their ceilings, see ShadowCeilingPass, in one texture with the slices of both.
//
// Depth is reversed and exact, without bias, and it is cleared to 0.
//
// Ownership: CascadedShadows. Threads: the Render Thread.
class ShadowMaps
{
public:
    static constexpr nvrhi::Format kFormat = nvrhi::Format::D32;

    explicit ShadowMaps(const RendererContext& context) noexcept
        : m_context(context)
    {
    }

    ShadowMaps(const ShadowMaps&) = delete;
    ShadowMaps& operator=(const ShadowMaps&) = delete;

    enum class UpdateResult : std::uint8_t
    {
        Same,
        Created, // The contents are undefined.
        Failed, // Without memory, logged once for each size. There are no textures: draw without shadows.
    };

    // Makes the textures again if what is asked for is another size, and releases them with a count of 0. resolution: of
    // CascadeSettings.
    UpdateResult Update(std::uint32_t resolution, std::uint32_t count);

    // Texels of the side of the maps. Less than what was asked for if the device cannot allocate that at once. 0 without them.
    std::uint32_t GetResolution() const noexcept { return m_resolution; }

    std::uint32_t GetStaticSlice(std::uint32_t cascade) const noexcept { return cascade; }
    std::uint32_t GetComposedSlice(std::uint32_t cascade) const noexcept { return m_count + cascade; }

    // Once for each graph. They require the textures (asserted).
    rendercore::RdgTextureId ImportFixed(rendercore::RenderGraph& graph) const;
    rendercore::RdgTextureId ImportComposed(rendercore::RenderGraph& graph) const;
    rendercore::RdgTextureId ImportCeilings(rendercore::RenderGraph& graph) const;

private:
    const RendererContext& m_context;
    // All of them or none.
    nvrhi::TextureHandle m_fixed;
    nvrhi::TextureHandle m_composed;
    nvrhi::TextureHandle m_ceilings;
    std::uint32_t m_resolution = 0;
    std::uint32_t m_askedResolution = 0; // Of the last Update, also if it failed.
    std::uint32_t m_count = 0;
};

} // namespace reality::renderer
