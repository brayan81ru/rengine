#pragma once

#include "Deferred/MeshPassPipelines.h"
#include "Deferred/SceneDrawLists.h"
#include "Material/IMaterialPass.h"

#include <array>
#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
class SceneBindings;
struct GBuffer;
struct RendererContext;
struct SceneBufferIds;

// Draws the opaque and masked objects twice: only their depth, and then the G-buffer, where each pixel is shaded once.
// The first pass clears the depth to 0 and tests with Greater. The second one does not write it: it tests with Equal in
// the masked variants, so that their holes stay empty, and with GreaterOrEqual in the others.
//
// Front faces are counterclockwise, as in glTF, or clockwise in mirrored instances. Depth clip is on.
//
// With occlusion the depth is drawn in two parts, with the HZB in between:
//
//   depth(first, clear) -> HzbPass -> culling of the second phase -> depth(second) -> G-buffer(first and second)
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class DeferredGeometry final : public IMaterialPass
{
public:
    // Without pipelines, which MaterialPrograms adds. nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<DeferredGeometry> Create(const RendererContext& context, const SceneBindings& bindings);

    DeferredGeometry(const DeferredGeometry&) = delete;
    DeferredGeometry& operator=(const DeferredGeometry&) = delete;

    void AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency) override;
    void RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency) override;
    rendercore::PipelineStatus GetProgramStatus(MaterialProgramId id) const override;
    rendercore::PipelineStatus GetMeshletStatus(MaterialProgramId id) const override;

    // programs: where this pass was added. It, scene and meshes must not change until the graph has been executed, and
    // neither the set of the bindings.
    // isFirst: clears the depth to 0. Otherwise it keeps what there is. Without lists it only clears.
    // Here and in the next one, the clusters go in a pass of their own, see SceneDrawLists.
    void AddDepthPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MaterialPrograms& programs,
                      const GpuScene& scene, const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                      const SceneDrawLists& lists, bool isFirst);

    // Once for each graph. phases: every list whose depth was drawn, one or two (asserted: at most two). It clears
    // sceneColor to 0 and discards the previous contents of the other targets.
    void AddGBufferPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MaterialPrograms& programs,
                        const GpuScene& scene, const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                        std::span<const SceneDrawLists> phases);

private:
    DeferredGeometry(const RendererContext& context, const SceneBindings& bindings) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    MeshPassPipelines m_depthPipelines;
    MeshPassPipelines m_gbufferPipelines; // With the same layouts.
    std::array<SceneDrawLists, 2> m_gbufferPhases; // Until the graph is executed: they do not fit in its function.
};

} // namespace reality::renderer
