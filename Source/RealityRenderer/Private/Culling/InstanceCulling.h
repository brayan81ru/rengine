#pragma once

#include "Culling/CullingPhase.h"
#include "Culling/InstanceDrawLists.h"
#include "ShaderTypes/CullingConstants.h"

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class GpuScene;
class SceneBindings;
struct CullingView;
struct HzbView;
struct RendererContext;
struct SceneBufferIds;

// Chooses in a compute shader, Shaders/Culling/InstanceCulling.hlsl, which instances of GpuScene are drawn and with which
// LOD. One thread for each slot or, in the second pass, for each deferred instance:
//
//   1. Flags of the view. 2. Frustum, with the box of the mesh. 3. HZB, with the same box: see Shaders/Culling/Hzb.hlsli.
//   4. An instance with clusters goes to the list of ClusterCulling. The others choose their LOD, with LodMetric, and
//      each of its opaque submeshes adds one to the instanceCount of its command, and its VisibleDraw to its range.
//
// The commands start as a copy of DrawBatches::GetCommands, and all of them are drawn, also those without instances:
// drawIndexedIndirectCount is not needed, see DrawBatches. With no instances at all, the lists are Invalid.
//
// The order of the instances of a command changes from run to run. It does not matter for opaque surfaces, except where
// two of them have exactly the same depth.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class InstanceCulling
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready.
    static std::unique_ptr<InstanceCulling> Create(const RendererContext& context, const SceneBindings& bindings);

    InstanceCulling(const InstanceCulling&) = delete;
    InstanceCulling& operator=(const InstanceCulling&) = delete;

    // Declares the passes of a phase of a view. scene: it must not change until the graph has been executed.
    // - hzb: Single ignores it. First, HzbPass::GetPrevious; if it is not valid, nothing is deferred. Second, the one of
    //   HzbPass::AddPasses.
    // - first: the lists of the phase First of the same view. Only for Second.
    // - counters: a CullingCounters that is already zero or has the first phase. Invalid: nobody counts.
    InstanceDrawLists AddPasses(rendercore::RenderGraph& graph, const GpuScene& scene, const SceneBufferIds& sceneBuffers,
                                const CullingView& view, CullingPhase phase, const HzbView& hzb,
                                const InstanceDrawLists* first, rendercore::RdgBufferId counters);

private:
    static constexpr std::uint32_t kMaxViewsPerFrame = 80; // Calls to AddPasses for each graph: up to 72 are shadows.

    InstanceCulling(const RendererContext& context, const SceneBindings& bindings) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::BufferHandle m_constantsBuffer; // Volatile, CullingConstants: with versions for several views in each frame.

    // Of the last AddPasses, until their graph is executed: they do not fit in the functions of the passes. In turns.
    std::array<CullingConstants, kMaxViewsPerFrame> m_constants;
    std::uint32_t m_nextConstants = 0;

    // One for each entry of the shader. Their sets come from the BindingSetCache: the lists are transient.
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingLayoutHandle m_firstLayout;
    nvrhi::BindingLayoutHandle m_deferredLayout;
    rendercore::ComputePipelineId m_allPipeline = rendercore::ComputePipelineId::Invalid; // Without HZB.
    rendercore::ComputePipelineId m_firstPipeline = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_deferredPipeline = rendercore::ComputePipelineId::Invalid;
};

} // namespace reality::renderer
