#pragma once

#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"

#include <RealityRenderCore/Bindings/BindingSetCache.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
}

namespace reality::renderer
{

class IMaterialPass;
class MaterialPrograms;
class RayTracingMeshes;
class SceneResources;
struct SceneAssetUpdates;

// What the SceneRenderers of several views have in common, once: the meshes, textures and materials of the assets, their
// BLAS and the pipelines. The rest is of each view: its GpuScene, its TLAS, its passes, and what they keep from one frame
// to the next, such as the HZB and the shadows.
//
// The passes of each view are added to the same MaterialPrograms, because the materials keep the number of their program.
// They ask for the same pipelines, see BindingLayoutCache, so another view compiles none.
//
// Ownership: shared by those SceneRenderers. What is given to the constructor must outlive it.
// Threads: the Render Thread.
class SharedRenderResources
{
public:
    // registry and generated: see SceneRenderer::Create.
    SharedRenderResources(rhi::Device& device, rendercore::PipelineLibrary& pipelines, rhi::BindlessTables& tables,
                          rhi::SamplerCache& samplers, const core::MaterialShaderRegistry& registry,
                          rendercore::GeneratedShaderSource& generated);
    ~SharedRenderResources();

    SharedRenderResources(const SharedRenderResources&) = delete;
    SharedRenderResources& operator=(const SharedRenderResources&) = delete;

    const RendererContext& GetContext() const noexcept { return m_context; }

    // The passes of a new view that draw with the shaders of the materials. The first call creates everything else: before
    // it, only GetContext may be used. false, with the reason logged, if something could not be created.
    bool AddPasses(std::span<IMaterialPass* const> passes);
    void RemovePasses(std::span<IMaterialPass* const> passes) noexcept; // Before they are destroyed.

    // SceneRenderer::ApplyAssets: once for each frame, whatever the number of views, and before any of them.
    bool Apply(const SceneAssetUpdates& updates);

    MaterialPrograms& GetPrograms() const noexcept { return *m_programs; }
    rendercore::GeneratedShaderSource& GetGenerated() const noexcept { return m_generated; }
    const SceneResources& GetResources() const noexcept { return *m_resources; }

    // nullptr without ray tracing. An Apply that fails destroys it: a build from undefined indices may hang the GPU.
    const RayTracingMeshes* GetRayTracingMeshes() const noexcept { return m_rayTracingMeshes.get(); }

    // Changes with the assets: each view must then call GpuScene::Invalidate, also if it did not draw in that frame.
    std::uint64_t GetVersion() const noexcept { return m_version; }

    // Of the last Apply. Otherwise the buffer of materials may lack some.
    bool AreAssetsReady() const noexcept { return m_areAssetsReady; }

private:
    const core::MaterialShaderRegistry& m_registry;
    rendercore::GeneratedShaderSource& m_generated;
    rendercore::BindingSetCache m_bindingSets;
    BindingLayoutCache m_layouts;
    RendererContext m_context; // The parts below refer to it.
    std::unique_ptr<MaterialPrograms> m_programs;
    std::unique_ptr<SceneResources> m_resources; // Its materials request programs.
    std::unique_ptr<RayTracingMeshes> m_rayTracingMeshes;
    std::uint64_t m_version = 0;
    bool m_areAssetsReady = true;
};

} // namespace reality::renderer
