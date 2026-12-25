#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRHI/RayTracing/BlasId.h>

#include <cstdint>
#include <memory>
#include <unordered_map>

namespace reality::rhi
{
class BlasPool;
struct BlasPoolStats;
}

namespace reality::renderer
{

class MeshTables;
struct RendererContext;
struct SceneAssetUpdates;

// The BLAS of the meshes, which all the views and instances share. Each RayTracingScene has a TLAS with them. It exists
// only with RendererContext::isRayTracing.
//
// Geometry of a BLAS: LOD 0 of the mesh, whole, also if it has clusters. The clusters that raster draws depend on the
// view, and Vulkan can only build a BLAS from clusters with an extension of one vendor. The errors of the clusters and of
// the LODs are distances to LOD 0, so it is the only level from which what is drawn never differs more than the threshold
// in pixels of the main view. Rays that start at a drawn surface must allow for that distance.
//
// One geometry for each submesh, in the order of the file. The geometries are not marked as opaque, because materials
// belong to the instance.
//
// Ownership: SharedRenderResources. Threads: the Render Thread, which is the one that submits to the device.
class RayTracingMeshes
{
public:
    struct Mesh
    {
        rhi::BlasId blas = rhi::BlasId::Invalid;
        std::uint32_t submeshCount = 0; // Of LOD 0: its geometries.
    };

    // nullptr, with the reason logged, if it failed: the renderer continues without ray tracing.
    static std::unique_ptr<RayTracingMeshes> Create(const RendererContext& context);
    ~RayTracingMeshes();

    RayTracingMeshes(const RayTracingMeshes&) = delete;
    RayTracingMeshes& operator=(const RayTracingMeshes&) = delete;

    // Exactly once in each frame, after SceneResources::Apply, whose vertices and indices have to be submitted, and before
    // any RayTracingScene::AddBuildPass. It submits the builds and the compactions that are ready, which changes the
    // addresses: so not between the views of a frame. A mesh whose BLAS could not be built is logged and is not seen by
    // the rays.
    void ApplyAssets(const SceneAssetUpdates& updates, const MeshTables& meshes);

    // nullptr if it is not there. Valid until the next ApplyAssets.
    const Mesh* Find(core::AssetId id) const noexcept;

    // Of the current frame. 0 if it is Invalid or has not been built.
    std::uint64_t GetAddress(rhi::BlasId blas) const noexcept;

    const rhi::BlasPoolStats& GetStats() const noexcept;

private:
    explicit RayTracingMeshes(std::unique_ptr<rhi::BlasPool> pool) noexcept;

    std::unique_ptr<rhi::BlasPool> m_pool;
    std::unordered_map<std::uint64_t, Mesh> m_meshes; // By the value of the id.
};

} // namespace reality::renderer
