#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRHI/RayTracing/BlasId.h>
#include <RealityRenderCore/RDG/RdgAccelStructId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::rhi
{
class BlasPool;
class Tlas;
struct BlasPoolStats;
}

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
struct RendererContext;
struct SceneAssetUpdates;
struct SceneProxy;

// The scene for the shaders that trace rays: a BLAS for each mesh, and a TLAS with the objects of the GpuScene. It exists
// only with RendererContext::isRayTracing.
//
// Geometry of a BLAS: LOD 0 of the mesh, whole, also if it has clusters. The clusters that raster draws depend on the
// view, and a BLAS is shared by all the views and instances; Vulkan can only build one from clusters with an extension of
// one vendor. The errors of the clusters and of the LODs are distances to LOD 0, so it is the only level from which what is
// drawn never differs more than the threshold in pixels of the main view. Rays that start at a drawn surface must allow
// for that distance.
//
// One geometry for each submesh, in the order of the file, so a hit finds everything with the tables of raster:
//   slot     = InstanceID()                                      GpuInstanceData, and so GpuMeshData and GpuLodData
//   draw     = GpuInstanceData::firstDraw + GeometryIndex()      InstanceDrawData, and so the material
//   triangle = PrimitiveIndex()                                  of the submesh
// The passes that trace receive all of it in a RayTracingView, and read it with Shaders/RayTracing/RayScene.hlsli.
//
// Instances: the objects with some submesh of LOD 0 that does not blend, visible or not, relative to the camera as
// MeshInstance::localToRelative; except those with a scale of zero, see rhi::Tlas::Build. The geometries are not marked as opaque, because materials belong to the instance:
// ForceOpaque if no submesh of LOD 0 is masked or blends. In the others the shader decides each candidate. The mask has
// RayTracingView::kCasterRays only in those that cast shadows. Front faces are counterclockwise, also in mirrored instances, because
// Vulkan decides it in the space of the mesh.
//
// Ownership: SceneRenderer. Threads: the Render Thread, which is the one that submits to the device.
class RayTracingScene
{
public:
    // nullptr, with the reason logged, if it failed: the renderer continues without ray tracing.
    static std::unique_ptr<RayTracingScene> Create(const RendererContext& context);
    ~RayTracingScene();

    RayTracingScene(const RayTracingScene&) = delete;
    RayTracingScene& operator=(const RayTracingScene&) = delete;

    // Exactly once for each SceneResources::Apply, after it: the vertices and indices have to be submitted. A mesh whose
    // BLAS could not be built is logged and is not seen by the rays. If the meshes change it also submits the builds, so that
    // nothing piles up while no frame is drawn, such as with the window minimized.
    void ApplyAssets(const SceneAssetUpdates& updates, const MeshTables& meshes);

    // Exactly once after each GpuScene::Update, with the same scene: it only looks again at the objects that this one says
    // that have changed. Submits the pending builds and compactions, and declares the pass that builds the TLAS. Invalid
    // if there is no memory, which is logged: trace nothing.
    // programs: the objects that it hides whole are not there, so that they have no shadow. nullptr: none.
    rendercore::RdgAccelStructId AddBuildPass(rendercore::RenderGraph& graph, const SceneProxy& scene,
                                              const GpuScene& gpuScene,
                                              const MaterialPrograms* programs = nullptr);

    // Of the last AddBuildPass.
    std::uint32_t GetInstanceCount() const noexcept { return static_cast<std::uint32_t>(m_instances.size()); }
    const rhi::BlasPoolStats& GetBlasStats() const noexcept;

private:
    struct Mesh
    {
        rhi::BlasId blas = rhi::BlasId::Invalid;
        std::uint32_t submeshCount = 0; // Of LOD 0: its geometries.
    };

    // What does not change while the object does not, by its slot of the GpuScene.
    struct Instance
    {
        nvrhi::rt::IndirectInstanceDesc desc; // Without the translation nor the address of the BLAS.
        rhi::BlasId blas = rhi::BlasId::Invalid; // Invalid: the rays do not see it.
        std::uint32_t firstDraw = 0; // Of LOD 0, see GpuScene::GetDraws.
        std::uint32_t drawCount = 0;
    };

    Instance MakeInstance(const GpuScene& gpuScene, std::uint32_t slot, core::AssetId mesh) const;

    // Whether every submesh of an object that the rays see is hidden.
    static bool IsHidden(const GpuScene& gpuScene, const MaterialPrograms& programs, const Instance& instance);

    RayTracingScene(std::unique_ptr<rhi::BlasPool> pool, std::unique_ptr<rhi::Tlas> tlas) noexcept;

    std::unique_ptr<rhi::BlasPool> m_pool;
    std::unique_ptr<rhi::Tlas> m_tlas;
    std::unordered_map<std::uint64_t, Mesh> m_meshes; // By the value of the id.
    std::vector<Instance> m_slots; // By slot. Those that are free have any value.
    std::vector<nvrhi::rt::IndirectInstanceDesc> m_instances; // Of the pass, until the graph has been executed.
};

} // namespace reality::renderer
