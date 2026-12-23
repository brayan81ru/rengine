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

// The maps of the point and spot lights, which live from frame to frame: an array of D32 with two slices for each page. A
// tile is in the same place of both: the static slice has what does not move, and the composed one everything, only where
// something moves. The same scheme as ShadowMaps.
//
// D32 and not D16: with a near plane of 5 cm, 16 bits of 1 / z are steps of 8 mm at 5 meters, almost as large as the bias,
// and of 38 mm with one of 1 cm: there would be acne.
//
// Memory: 2 * pages * size^2 * 4 bytes: 32 MiB with one page of 2048, 128 with 4096 and 512 with 8192. The ceilings, see
// ShadowCeilingPass, add 1/4096.
//
// Ownership: LocalShadows. Threads: the Render Thread.
class ShadowAtlas
{
public:
    static constexpr nvrhi::Format kFormat = nvrhi::Format::D32; // ShadowMaps::kFormat: the same pipelines.

    explicit ShadowAtlas(const RendererContext& context) noexcept
        : m_context(context)
    {
    }

    ShadowAtlas(const ShadowAtlas&) = delete;
    ShadowAtlas& operator=(const ShadowAtlas&) = delete;

    enum class UpdateResult : std::uint8_t
    {
        Same,
        Created, // The contents are undefined, and the size may be less than the one asked for.
        Failed, // Without memory, logged once for each size. There is no texture: draw without these shadows.
    };

    // Makes the textures again if what is asked for is not what was asked for the last time, and releases them with no
    // pages. See ShadowTextureFactory for the limit.
    UpdateResult Update(std::uint32_t size, std::uint32_t pageCount);

    std::uint32_t GetSize() const noexcept { return m_size; } // Of the texture. 0 without it.
    std::uint32_t GetPageCount() const noexcept { return m_pageCount; }

    std::uint32_t GetStaticSlice(std::uint32_t page) const noexcept { return page; }
    std::uint32_t GetComposedSlice(std::uint32_t page) const noexcept { return m_pageCount + page; }

    // Once for each graph. Requires a texture (asserted).
    rendercore::RdgTextureId Import(rendercore::RenderGraph& graph) const;
    rendercore::RdgTextureId ImportCeilings(rendercore::RenderGraph& graph) const;

private:
    const RendererContext& m_context;
    nvrhi::TextureHandle m_texture;
    nvrhi::TextureHandle m_ceilings; // If there is a texture.
    std::uint32_t m_size = 0;
    std::uint32_t m_pageCount = 0;
    std::uint32_t m_askedSize = 0; // Of the last Update, also if it failed.
    std::uint32_t m_askedPageCount = 0;
};

} // namespace reality::renderer
