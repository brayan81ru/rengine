#pragma once

#include "Resources/GpuMeshLod.h"

#include <RealityCore/Formats/AssetId.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace reality::core
{
class MeshView;
}

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

struct RendererContext;

// The meshes of the assets, by id, with all their levels of detail.
//
// The size of the 16-bit indices of a mesh may not be a multiple of 4, which rhi::ResourceUploader requires: the
// buffer is rounded up, and its last bytes are zero.
//
// Ownership: SceneResources. It gives the bindless indices back when it is destroyed.
// Threads: the Render Thread.
class MeshResources
{
public:
    explicit MeshResources(const RendererContext& context) noexcept;
    ~MeshResources();

    MeshResources(const MeshResources&) = delete;
    MeshResources& operator=(const MeshResources&) = delete;

    // Creates its buffers and records the copies. id: not there yet (asserted). false, with the reason logged and
    // nothing kept, if one could not be created, such as with streams of 4 GiB or more.
    bool Load(core::AssetId id, const core::MeshView& view, rhi::ResourceUploader& uploader);

    // Does nothing if it is not there, because its creation failed.
    void Release(core::AssetId id);

    // From the most to the least detailed. Empty if it is not there. Valid until it is released.
    std::span<const GpuMeshLod> Find(core::AssetId id) const noexcept;

    std::size_t GetCount() const noexcept { return m_meshes.size(); }

private:
    const RendererContext& m_context;
    std::unordered_map<std::uint64_t, std::vector<GpuMeshLod>> m_meshes; // By the value of the id.
};

} // namespace reality::renderer
