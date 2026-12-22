#pragma once

#include <RealityRHI/Bindless/BindlessTextureIndex.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace reality::rhi
{
class BindlessTables;
class Device;
} // namespace reality::rhi

namespace reality::sandbox
{

// The textures of the demo: generated, uploaded and added to the bindless table.
//
// CVars, read once by Create: sys.Sandbox.Texture.Count (1 to 64) and .Size (texels per side, 4 to
// 2048).
//
// Lifetime: the tables must outlive it.
// Threads: the thread that submits to the device.
class TextureGallery
{
public:
    // nullptr, with the reason logged, if not even one texture could be created. A full table only
    // leaves it with fewer textures.
    static std::unique_ptr<TextureGallery> Create(rhi::Device& device, rhi::BindlessTables& tables);

    // Releases the indices; the tables keep the textures while the GPU may read them.
    ~TextureGallery();

    TextureGallery(const TextureGallery&) = delete;
    TextureGallery& operator=(const TextureGallery&) = delete;

    std::uint32_t GetCount() const noexcept { return static_cast<std::uint32_t>(m_indices.size()); }

    // number < GetCount().
    rhi::BindlessTextureIndex GetIndex(std::uint32_t number) const { return m_indices[number]; }

private:
    explicit TextureGallery(rhi::BindlessTables& tables) noexcept;

    rhi::BindlessTables& m_tables;
    std::vector<rhi::BindlessTextureIndex> m_indices;
};

} // namespace reality::sandbox
