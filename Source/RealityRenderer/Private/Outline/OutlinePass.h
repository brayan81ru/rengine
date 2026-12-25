#pragma once

#include "Deferred/MeshPassPipelines.h"
#include "Material/IMaterialPass.h"
#include "Outline/OutlineSettings.h"
#include "Resources/OnDemandPipeline.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::rhi
{
class Device;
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
struct SceneDrawLists;

// Draws a line of constant thickness around the silhouette of each selected mesh, of its color. After the tone mapping
// and only on frames with a selection: the others pay nothing, and the depth of the scene needs no stencil.
//
//   1. Selection   the selected meshes in a D32S8 of their own, which starts at 0: depth test Greater, and stencil 1.
//                  With the shaders of the depth prepass, so masked materials keep their holes.
//      Identity    the same meshes again with depth test Equal: which object each pixel is, and its color.
//   2. Seeds       a triangle that covers the screen with stencil test Equal 1: each pixel of the silhouette writes
//                  its own coordinates. The rest keep kNoSeed, the color of the clear.
//   3. Jump flood  GetJumpPassCount passes between two textures: each pixel keeps the nearest seed of the nine that it
//                  looks at. Raster passes: storage images of this format are optional in Vulkan, targets are not.
//   4. Composite   over the output, where the distance to the seed is in (0, thickness + 0.5), with half a pixel of
//                  antialiasing. Inside, only where another selected object in front is that near (up to
//                  kMaxInnerRadius pixels), so that each one has its own line.
//
// A pixel of the outline takes the color of its seed: hidden if depth(scene) > depth(selection) there, visible if they
// are equal. They are exactly equal because both passes use the same vertex shader, whose position is precise. So one
// object may have both colors at once, and none of the selected ones hides another.
//
// Sources: Rong and Tan, "Jump Flooding in GPU with Applications to Voronoi Diagram and Distance Transform", I3D 2006;
// Golus, "The Quest for Very Wide Outlines", 2020, for the use of the stencil and the distance.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class OutlinePass final : public IMaterialPass
{
public:
    // Vulkan does not require this one but either it or D24S8. Every GPU that the engine accepts is expected to have it.
    static constexpr nvrhi::Format kSelectionFormat = nvrhi::Format::D32S8;

    // The instance plus 1, 0 where there is none, and MeshProxy::outlineColor.
    static constexpr nvrhi::Format kIdentityFormat = nvrhi::Format::RG32_UINT;

    // Pixels of the line between two objects, at most. MAX_INNER_RADIUS of Shaders/Outline/Outline.hlsl.
    static constexpr std::uint32_t kMaxInnerRadius = 8;

    // Coordinates of the seed, in pixels.
    static constexpr nvrhi::Format kSeedFormat = nvrhi::Format::RG16_UINT;
    static constexpr std::uint32_t kNoSeed = 0xFFFF; // In both channels.

    // false, logged, if the device cannot draw to and sample the formats. SceneRenderer then goes on without outline.
    static bool IsSupported(const rhi::Device& device);

    // Without the pipelines of the meshes, which MaterialPrograms adds. nullptr, with the reason logged, if something
    // could not be created. isRequired: there will be a selection, as in the editor, so everything is requested from the
    // start and a program is not used until its outline is ready too. Otherwise, when Prepare is called.
    static std::unique_ptr<OutlinePass> Create(const RendererContext& context, const SceneBindings& bindings,
                                               nvrhi::Format outputFormat, bool isRequired);

    OutlinePass(const OutlinePass&) = delete;
    OutlinePass& operator=(const OutlinePass&) = delete;

    void AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency) override;
    void RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency) override;
    rendercore::PipelineStatus GetProgramStatus(MaterialProgramId id) const override;
    rendercore::PipelineStatus GetMeshletStatus(MaterialProgramId id) const override;

    // Before AddPasses, in a frame that needs it. programs: where this pass was added. Requests what has not been requested,
    // without waiting. false while something is missing: there is no outline yet.
    bool Prepare(const MaterialPrograms& programs);

    // Nothing is declared without lists or without thickness. After DeferredGeometry.
    // lists: of CullingView::ForSelection. programs: where this pass was added. It, scene and meshes must not change until the graph has been executed, and
    // neither the set of the bindings. output: its contents are kept.
    // isSeparating: there is more than one object to tell apart.
    void AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MaterialPrograms& programs, const GpuScene& scene,
                   const MeshTables& meshes, const SceneBufferIds& sceneBuffers, const SceneDrawLists& lists,
                   const OutlineSettings& settings, bool isSeparating,
                   rendercore::RdgTextureId output);

private:
    OutlinePass(const RendererContext& context, const SceneBindings& bindings, nvrhi::Format outputFormat,
                bool isRequired) noexcept;

    void RequestProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency);

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::Format m_outputFormat;
    bool m_isRequired;
    std::uint32_t m_requestedCount = 0; // Programs, without m_isRequired. See Prepare.
    std::uint32_t m_finishedCount = 0;
    nvrhi::BindingLayoutHandle m_jumpFloodLayout;
    nvrhi::BindingLayoutHandle m_compositeLayout;
    MeshPassPipelines m_selectionPipelines;
    MeshPassPipelines m_identityPipelines; // With the layouts of m_selectionPipelines.
    OnDemandGraphicsPipeline m_seedPipeline;
    OnDemandGraphicsPipeline m_jumpFloodPipeline;
    OnDemandGraphicsPipeline m_compositePipeline;
};

} // namespace reality::renderer
