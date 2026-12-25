#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRHI/RayTracing/BlasId.h>
#include <RealityRenderCore/RDG/RdgAccelStructId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::rhi
{
class Tlas;
}

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class RayTracingMeshes;
struct RendererContext;
struct SceneProxy;

// The scene of a view for the shaders that trace rays: a TLAS with the objects of the GpuScene, over the BLAS of
// RayTracingMeshes. It exists only with RendererContext::isRayTracing.
//
// A BLAS has one geometry for each submesh, in the order of the file, so a hit finds everything with the tables of raster:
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
    // nullptr, with the reason logged, if it failed: the renderer continues without ray tracing. meshes must outlive its use.
    static std::unique_ptr<RayTracingScene> Create(const RendererContext& context, const RayTracingMeshes& meshes);
    ~RayTracingScene();

    RayTracingScene(const RayTracingScene&) = delete;
    RayTracingScene& operator=(const RayTracingScene&) = delete;

    // Exactly once after each GpuScene::Update, with the same scene: it only looks again at the objects that this one says
    // that have changed. After RayTracingMeshes::ApplyAssets of the frame. Declares the pass that builds the TLAS. Invalid
    // if there is no memory, which is logged: trace nothing.
    // programs: the objects that it hides whole are not there, so that they have no shadow. nullptr: none.
    rendercore::RdgAccelStructId AddBuildPass(rendercore::RenderGraph& graph, const SceneProxy& scene,
                                              const GpuScene& gpuScene,
                                              const MaterialPrograms* programs = nullptr);

    // Of the last AddBuildPass.
    std::uint32_t GetInstanceCount() const noexcept { return static_cast<std::uint32_t>(m_instances.size()); }

private:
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

    RayTracingScene(const RayTracingMeshes& meshes, std::unique_ptr<rhi::Tlas> tlas) noexcept;

    const RayTracingMeshes& m_meshes;
    std::unique_ptr<rhi::Tlas> m_tlas;
    std::vector<Instance> m_slots; // By slot. Those that are free have any value.
    std::vector<nvrhi::rt::IndirectInstanceDesc> m_instances; // Of the pass, until the graph has been executed.
};

} // namespace reality::renderer
