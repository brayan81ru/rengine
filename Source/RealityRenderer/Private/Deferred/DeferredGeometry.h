#pragma once

#include "Deferred/MeshPipelineSet.h"
#include "Deferred/SceneDrawLists.h"

#include <nvrhi/nvrhi.h>

#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class GpuScene;
class MeshTables;
class SceneBindings;
struct GBuffer;
struct RendererContext;
struct SceneBufferIds;

// Draws the opaque and masked objects twice: only their depth, and then the G-buffer, where each pixel is shaded once.
// It replaces GeometryPasses, which is gone after the Ticket 7.1, with the same tests of depth. What changes is that the
// lists come from the GPU, and that with occlusion the depth is drawn in two parts, with the HZB in between:
//
//   depth(first, clear) -> HzbPass -> culling of the second phase -> depth(second) -> G-buffer(first and second)
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class DeferredGeometry
{
public:
    // It blocks until all the pipelines are created, because there is no fallback for them. nullptr, with the reason
    // logged, if one failed.
    static std::unique_ptr<DeferredGeometry> Create(const RendererContext& context, const SceneBindings& bindings);

    DeferredGeometry(const DeferredGeometry&) = delete;
    DeferredGeometry& operator=(const DeferredGeometry&) = delete;

    // scene and meshes must not change until the graph has been executed, and neither the set of the bindings.
    // isFirst: clears the depth to 0. Otherwise it keeps what there is. Without lists it only clears.
    void AddDepthPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const GpuScene& scene,
                      const MeshTables& meshes, const SceneBufferIds& sceneBuffers, const SceneDrawLists& lists,
                      bool isFirst);

    // Once for each graph. phases: every list whose depth was drawn, one or two (asserted: at most two). It clears
    // sceneColor to 0 and discards the previous contents of the other targets.
    void AddGBufferPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const GpuScene& scene,
                        const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                        std::span<const SceneDrawLists> phases);

private:
    DeferredGeometry(const RendererContext& context, const SceneBindings& bindings) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::BindingLayoutHandle m_instanceLayout; // IndirectMeshPass::CreateLayout.
    nvrhi::BindingLayoutHandle m_clusterLayout;
    MeshPipelineSet m_depthPipelines;
    MeshPipelineSet m_gbufferPipelines;
};

} // namespace reality::renderer
