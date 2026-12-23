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

// The maps of the cascades, which live from frame to frame: an array of D32 with two slices for each cascade, the one with
// what does not move and the one with everything. One texture and not two, so that the shaders have one binding and choose
// with ShadowCascadeData::slice. The graph follows each slice on its own.
//
// Memory: 2 * count * resolution^2 * 4 bytes: with four cascades, 32 MiB with 1024, 128 with 2048, 512 with 4096 and
// 2048 with 8192.
//
// With them go their ceilings, see ShadowCeilingPass, with the same slices.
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
        Failed, // Without memory, logged once for each size. There is no texture: draw without shadows.
    };

    // Makes the texture again if the size is another one, and releases it with a count of 0. resolution: of
    // CascadeSettings.
    UpdateResult Update(std::uint32_t resolution, std::uint32_t count);

    std::uint32_t GetStaticSlice(std::uint32_t cascade) const noexcept { return cascade; }
    std::uint32_t GetComposedSlice(std::uint32_t cascade) const noexcept { return m_count + cascade; }

    // Once for each graph. Requires a texture (asserted).
    rendercore::RdgTextureId Import(rendercore::RenderGraph& graph) const;
    rendercore::RdgTextureId ImportCeilings(rendercore::RenderGraph& graph) const;

private:
    const RendererContext& m_context;
    nvrhi::TextureHandle m_texture;
    nvrhi::TextureHandle m_ceilings; // If there is a texture.
    std::uint32_t m_resolution = 0; // Of the last Update, also if it failed.
    std::uint32_t m_count = 0;
};

} // namespace reality::renderer
