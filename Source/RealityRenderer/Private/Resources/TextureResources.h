#pragma once

#include "Resources/GpuTexture.h"

#include <RealityCore/Formats/AssetId.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace reality::core
{
class TextureView;
}

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

struct RendererContext;

// The textures of the assets, by id, all in the bindless tables.
//
// Ownership: SceneResources. It gives the indices back when it is destroyed.
// Threads: the Render Thread.
class TextureResources
{
public:
    explicit TextureResources(const RendererContext& context) noexcept;
    ~TextureResources();

    TextureResources(const TextureResources&) = delete;
    TextureResources& operator=(const TextureResources&) = delete;

    // Creates it and records the copy of all its subresources: 2D, 3D, arrays and cubes. id: not there yet (asserted).
    // false, with the reason logged and nothing kept, if the device does not support its format or its size, or there
    // is no room for it.
    bool Load(core::AssetId id, const core::TextureView& view, rhi::ResourceUploader& uploader);

    // Does nothing if it is not there, because its creation failed.
    void Release(core::AssetId id);

    // The same for Find and Load, but what already has its index can use it until FreeRetired.
    void Retire(core::AssetId id);
    void FreeRetired();

    // nullptr if it is not there. Valid until it is released.
    const GpuTexture* Find(core::AssetId id) const noexcept;

    std::size_t GetCount() const noexcept { return m_textures.size(); }

private:
    const RendererContext& m_context;
    std::unordered_map<std::uint64_t, GpuTexture> m_textures; // By the value of the id.
    std::vector<GpuTexture> m_retired;
    std::uint64_t m_nextSerial = 1;
};

} // namespace reality::renderer
