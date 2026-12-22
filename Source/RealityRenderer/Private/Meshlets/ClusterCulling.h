#pragma once

#include "Culling/CullingPhase.h"
#include "Meshlets/ClusterDrawLists.h"

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class SceneBindings;
struct CullingView;
struct HzbView;
struct InstanceDrawLists;
struct MeshletSettings;
struct RendererContext;
struct SceneBufferIds;

// Chooses which clusters of the visible instances are drawn, each part of a mesh with the detail that its error on the
// screen allows. In compute shaders, Shaders/Meshlets:
//
//   1. Traversal   from the roots, one pass of the graph for each level of the nodes: it goes on where the error of what
//                  would replace the children is not acceptable and the sphere is in the frustum. The passes are those
//                  of the deepest mesh, known by the CPU, and each one is an indirect dispatch over the list that the
//                  previous one filled. There is no loop that waits for other threads, which not all the GPUs allow.
//   2. Clusters    of the groups that are left: the error of the cluster must be acceptable, see docs/formats/rmesh.md.
//                  Then frustum, cone, if the material is one-sided, and HZB with the box of its sphere. What the HZB
//                  hides is deferred in the phase First; the second one tests it, besides the clusters of the deferred
//                  instances. Neither a node nor a group is tested against the HZB: they would need lists of their own.
//   3. Buckets     orders the clusters by pipeline, from the counts of the previous step.
//   4. Triangles   only with ClusterBackend::IndexBuffer: writes the index buffer.
//
// Clusters whose material blends are never drawn here: InstanceDrawData::kNotOpaque.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class ClusterCulling
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready.
    static std::unique_ptr<ClusterCulling> Create(const RendererContext& context, const SceneBindings& bindings);

    ClusterCulling(const ClusterCulling&) = delete;
    ClusterCulling& operator=(const ClusterCulling&) = delete;

    // Declares the passes of a phase of a view. view, phase, hzb and counters: those given to InstanceCulling.
    // - instances: what it returned for that phase.
    // - first: the lists of the phase First of the same view. Only for Second.
    // - nodeDepth: MeshTables::GetMaxNodeDepth. With 0, or without a list of instances, everything is Invalid.
    ClusterDrawLists AddPasses(rendercore::RenderGraph& graph, const SceneBufferIds& sceneBuffers,
                               const InstanceDrawLists& instances, const CullingView& view,
                               const MeshletSettings& settings, CullingPhase phase, const HzbView& hzb,
                               const ClusterDrawLists* first, std::uint32_t nodeDepth,
                               rendercore::RdgBufferId counters);

private:
    ClusterCulling(const RendererContext& context, const SceneBindings& bindings) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::BufferHandle m_constantsBuffer; // Volatile, CullingConstants: with versions for several views in each frame.
    // Their sets come from the BindingSetCache: the lists are transient.
    nvrhi::BindingLayoutHandle m_traversalLayout;
    nvrhi::BindingLayoutHandle m_clusterLayout;
    nvrhi::BindingLayoutHandle m_bucketLayout;
    nvrhi::BindingLayoutHandle m_triangleLayout;
    rendercore::ComputePipelineId m_rootPipeline = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_nodePipeline = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_clusterPipeline = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_bucketPipeline = rendercore::ComputePipelineId::Invalid; // First place of each one.
    rendercore::ComputePipelineId m_scatterPipeline = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_trianglePipeline = rendercore::ComputePipelineId::Invalid;
};

} // namespace reality::renderer
