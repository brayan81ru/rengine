#pragma once

#include "Deferred/MeshPassPipelines.h"
#include "Material/IMaterialPass.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RdgPassContext;
class RenderGraph;
}

namespace reality::renderer
{

class GpuScene;
class MaterialPrograms;
class MeshTables;
class SceneBindings;
struct RendererContext;
struct SceneBufferIds;
struct SceneDrawLists;
struct ShadowDepthTarget;
struct TexelRect;

// Draws the depth of the opaque and masked objects from a light, with IndirectMeshPass and its same vertex and mesh
// shaders. It knows nothing of cascades nor of tiles: CascadedShadows and LocalShadows use it.
//
// - Opaque without pixel shader; masked with maskedPS, so its holes let the light through.
// - Materials that blend are not in the lists: they cast no shadow. See docs/architecture/shadows.md.
// - Both faces, whatever the material: a wall with a single side does not let the light in from behind. On closed meshes
//   the map is the same, because the front face is always nearer to the light. So the culling must not use the cones of the
//   clusters: MeshletSettings::isConeCulling = false in its views.
// - Reversed depth, Greater. No depth bias, see ShadowBiasSettings. Depth clip on: it cannot be turned off with mesh
//   shaders nor in MoltenVK, so the range of the projection has to reach what casts the shadows.
//
// It has its own SceneBindings, with the ViewConstants of the light in place of those of the camera. That buffer is
// volatile: each pass writes its own before drawing, and the one of the camera does not change.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class ShadowDepthPass final : public IMaterialPass
{
public:
    static constexpr std::uint32_t kMaxPassesPerFrame = 144; // Calls to AddPasses for each graph.

    // Without pipelines, which MaterialPrograms adds. nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<ShadowDepthPass> Create(const RendererContext& context);
    ~ShadowDepthPass() override;

    ShadowDepthPass(const ShadowDepthPass&) = delete;
    ShadowDepthPass& operator=(const ShadowDepthPass&) = delete;

    void AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency) override;
    void RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency) override;
    rendercore::PipelineStatus GetProgramStatus(MaterialProgramId id) const override;
    rendercore::PipelineStatus GetMeshletStatus(MaterialProgramId id) const override;

    // As SceneBindings::Update: once per frame, after GpuScene::AddUploadPass and before AddPasses. false: do not draw.
    bool Update(const GpuScene& scene, const MeshTables& meshes, nvrhi::IBuffer& materials);

    // Declares the pass that draws the lists and, apart, the one of the clusters, as DeferredGeometry. Without lists it
    // only clears, or does nothing with RdgLoad::Keep. The parameters must not change until the graph has been executed,
    // except target and lists, which are copied.
    void AddPasses(rendercore::RenderGraph& graph, const ShadowDepthTarget& target, const MaterialPrograms& programs,
                   const GpuScene& scene, const MeshTables& meshes, const SceneBufferIds& sceneBuffers,
                   const SceneDrawLists& lists);

private:
    explicit ShadowDepthPass(const RendererContext& context) noexcept;

    void ClearRect(const rendercore::RdgPassContext& context, const TexelRect& rect) const;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer; // Volatile, ViewConstants.
    std::unique_ptr<SceneBindings> m_bindings;
    // Draws a triangle at depth 0, whatever there is: clears a part of a slice.
    rendercore::GraphicsPipelineId m_clearPipeline = rendercore::GraphicsPipelineId::Invalid;
    MeshPassPipelines m_pipelines;
    // Of the last AddPasses, until their graph is executed. In turns.
    std::array<glm::mat4, kMaxPassesPerFrame> m_viewProjections;
    std::uint32_t m_nextPass = 0;
};

} // namespace reality::renderer
