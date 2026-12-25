#pragma once

#include "Deferred/MeshPipelineDesc.h"
#include "Deferred/MeshPassPipelines.h"
#include "Deferred/MeshPipelineSet.h"

#include <RealityRenderCore/Shaders/PipelineStatus.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{
class RdgPassBuilder;
class RdgPassContext;
}

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
class SceneBindings;
struct ClusterDrawLists;
struct InstanceDrawLists;
struct MaterialProgram;
struct RendererContext;
struct SceneBufferIds;
struct SceneDrawLists;
struct TexelRect;

// What every raster pass that draws the scene shares. The vertices, of core::ShaderBaseDesc::m_vertexShader, have three
// entry points: the vertex shader for LODs, the one for ClusterBackend::IndexBuffer and the mesh shader. The pixel shaders
// are those of the materials, see Shaders/Material/SurfacePasses.hlsli.
//
// The three give the pixel shader the same varyings, from the same functions of Shaders/Scene/MeshVertex.hlsli; the
// material is one of them, not interpolated, so its textures are read with NonUniformResourceIndex. The position is
// precise and Invariant: two passes over the same lists have exactly the same depth.
//
// The calls of the CPU do not depend on the number of instances: for each bucket that some of them uses, see
// DrawBatchKey::GetBucket, one drawIndexedIndirect with all its commands and one more for its clusters, or two in the
// two-sided ones, see MeshPipelineSet. So at most 20 for each list and program. What MaterialPrograms hides is not drawn.
//
// Stateless. Threads: the Render Thread.
class IndirectMeshPass
{
public:
    // Set of the pass, after the one of SceneBindings. One buffer for each list, and the push constants.
    static constexpr std::uint32_t kVisibleDrawsSlot = 16; // StructuredBuffer<VisibleDraw>.
    static constexpr std::uint32_t kVisibleClustersSlot = 17; // StructuredBuffer<ClusterWorkItem>.
    static constexpr std::uint32_t kBucketsSlot = 18; // StructuredBuffer<uint2>. See ClusterDrawLists.
    static constexpr std::uint32_t kPushConstantsSlot = 19; // DrawListConstants.

    IndirectMeshPass() = delete;

    // The layout of that set. Whoever has pipelines creates it once and keeps it. isForClusters: with the slots 17 and
    // 18; otherwise with 16. nullptr, with the reason logged, if it failed.
    static nvrhi::BindingLayoutHandle CreateLayout(const RendererContext& context, bool isForClusters);

    // The state for a pass that writes only the depth, which starts at 0: the nearest, with the holes of masked
    // materials. Without the format of the target.
    static MeshPipelineDesc MakeDepthDesc(const MeshPipelineVariant& variant, const MaterialProgram& program);

    // Requests the pipelines of a variant, all those that the device can use. layouts: those of the pass. Those with mesh
    // shaders are never Required: the clusters have the index buffer.
    static void RequestPipelines(const RendererContext& context, const SceneBindings& bindings,
                                 const MeshPassPipelines& layouts, const MeshPipelineDesc& desc,
                                 rendercore::PipelineUrgency urgency, MeshPipelineSet& pipelines);
    static void RaisePipelines(const RendererContext& context, const MeshPipelineSet& pipelines,
                               rendercore::PipelineUrgency urgency);

    // Of the pipelines of the set without mesh shaders, see ProgramStatus; and of those with them, Ready if there are none.
    static rendercore::PipelineStatus GetStatus(const RendererContext& context, const MeshPipelineSet& pipelines);
    static rendercore::PipelineStatus GetMeshletStatus(const RendererContext& context, const MeshPipelineSet& pipelines);

    // Everything that Draw reads, in a pass that is being declared. Nothing if both lists are Invalid.
    static void DeclareReads(rendercore::RdgPassBuilder& pass, const SceneBufferIds& sceneBuffers,
                             const SceneDrawLists& lists);

    // Records the draws in rect, or in the whole of the framebuffer of the pass if it is empty. The lists that are Invalid draw nothing.
    // Instances and clusters with ClusterBackend::MeshShader must not be in the same pass, nor in passes that the graph
    // may merge: NVRHI restarts the render pass between them, without a barrier.
    static void Draw(const rendercore::RdgPassContext& pass, const RendererContext& context,
                     const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                     const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                     const SceneDrawLists& lists, const TexelRect& rect);
    static void Draw(const rendercore::RdgPassContext& pass, const RendererContext& context,
                     const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                     const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                     const SceneDrawLists& lists);

    // Of a pass that draws only in rect. Empty: everything.
    static nvrhi::Viewport GetViewport(const nvrhi::IFramebuffer& framebuffer, const TexelRect& rect);

private:
    // The two parts of Draw, with lists that are not Invalid.
    static void DrawInstances(const rendercore::RdgPassContext& pass, const RendererContext& context,
                              const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                              const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                              const InstanceDrawLists& lists, const TexelRect& rect);
    static void DrawClusters(const rendercore::RdgPassContext& pass, const RendererContext& context,
                             const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                             const MaterialPrograms& programs, const GpuScene& scene, const ClusterDrawLists& lists,
                             const TexelRect& rect);
};

} // namespace reality::renderer
