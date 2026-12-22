#pragma once

#include "Resources/GpuMaterial.h"
#include "ShaderTypes/MaterialData.h"

#include <RealityCore/Formats/AssetId.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace reality::core
{
class MaterialView;
}

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

class TextureResources;
struct RendererContext;

// The materials of the assets, by id, in one structured buffer of MaterialData. The first one is the default material:
// a dielectric of base color 0.5, perceptual roughness 0.5 and metallic 0.
//
// An index is free again at once when its material is released: the copies and the draws go to the same queue, in
// order, and NVRHI puts the barriers between them. The buffer doubles its size when it is full, which copies all of
// them again.
//
// Ownership: SceneResources.
// Threads: the Render Thread.
class MaterialResources
{
public:
    explicit MaterialResources(const RendererContext& context) noexcept;

    MaterialResources(const MaterialResources&) = delete;
    MaterialResources& operator=(const MaterialResources&) = delete;

    // Creates the buffer, with the default material. false, with the reason logged, if it failed.
    bool Create(rhi::ResourceUploader& uploader);

    // Fills a MaterialData, which Upload copies. id: not there yet (asserted). The textures must be loaded: it keeps
    // their indices, so SceneAssetUpdates never releases them before the material.
    //
    // Logged as warnings, once for each load:
    // - A shader other than core::CorePbrMaterial::kShader: false, and nothing is kept.
    // - Parameters and textures that the shader does not have, or of another type: ignored, see docs/formats/rmat.md.
    // - A texture that is not 2D: as if there was none.
    // - MaterialBlendMode::Blend: the material is kept, but nobody draws with it yet.
    bool Load(core::AssetId id, const core::MaterialView& view, const TextureResources& textures);

    // Does nothing if it is not there, because its load failed.
    void Release(core::AssetId id);

    // Records the copies of what has changed since the last call, each index once. After all the loads and releases of a
    // frame. false, with the reason logged, if it failed.
    bool Upload(rhi::ResourceUploader& uploader);

    // The default material if it is not there or id is zero.
    GpuMaterial Find(core::AssetId id) const noexcept;

    // Structured, always in the ShaderResource state. It changes when it grows: ask for it after every Upload.
    nvrhi::IBuffer* GetBuffer() const noexcept { return m_buffer.Get(); }

    std::size_t GetCount() const noexcept { return m_materials.size(); } // Without the default one.

private:
    bool CreateBuffer(std::uint32_t capacity);

    const RendererContext& m_context;
    nvrhi::BufferHandle m_buffer;
    std::unordered_map<std::uint64_t, GpuMaterial> m_materials; // By the value of the id.
    std::vector<MaterialData> m_data; // A copy of the buffer, by index.
    std::vector<std::uint32_t> m_freeIndices;
    std::vector<std::uint32_t> m_changedIndices; // Without repetitions.
};

} // namespace reality::renderer
