#pragma once

#include "Deferred/MeshPipelineVariant.h"
#include "Outline/OutlineSettings.h"

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>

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

class MeshBindings;
struct GBuffer;
struct MeshDraw;
struct RendererContext;

// Draws a line of constant thickness around the silhouette of all the selected meshes together. After the tone mapping
// and only on frames with a selection: the others pay nothing, and the depth of the scene needs no stencil.
//
//   1. Selection   the selected meshes in a D32S8 of their own, which starts at 0: depth test Greater, and stencil 1.
//                  With the shaders of the depth prepass, so masked materials keep their holes.
//   2. Seeds       a triangle that covers the screen with stencil test Equal 1: each pixel of the silhouette writes
//                  its own coordinates. The rest keep kNoSeed, the color of the clear.
//   3. Jump flood  GetJumpPassCount passes between two textures: each pixel keeps the nearest seed of the nine that it
//                  looks at. Raster passes: storage images of this format are optional in Vulkan, targets are not.
//   4. Composite   over the output, where the distance to the seed is in (0, thickness + 0.5), with half a pixel of
//                  antialiasing. The inside of the silhouette is not painted.
//
// A pixel of the outline takes the color of its seed: hidden if depth(scene) > depth(selection) there, visible if they
// are equal. They are exactly equal because both passes use the same vertex shader, whose position is precise. So one
// object may have both colors at once, and none of the selected ones hides another.
//
// Sources: Rong and Tan, "Jump Flooding in GPU with Applications to Voronoi Diagram and Distance Transform", I3D 2006;
// Golus, "The Quest for Very Wide Outlines", 2020, for the use of the stencil and the distance.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class OutlinePass
{
public:
    // Vulkan does not require this one but either it or D24S8. Every GPU that the engine accepts is expected to have it.
    static constexpr nvrhi::Format kSelectionFormat = nvrhi::Format::D32S8;

    // Coordinates of the seed, in pixels.
    static constexpr nvrhi::Format kSeedFormat = nvrhi::Format::RG16_UINT;
    static constexpr std::uint32_t kNoSeed = 0xFFFF; // In both channels.

    // false, logged, if the device cannot draw to and sample the formats. SceneRenderer then goes on without outline.
    static bool IsSupported(const rhi::Device& device);

    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<OutlinePass> Create(const RendererContext& context, const MeshBindings& bindings,
                                               nvrhi::Format outputFormat);

    OutlinePass(const OutlinePass&) = delete;
    OutlinePass& operator=(const OutlinePass&) = delete;

    // Nothing is declared without draws or without thickness. After GeometryPasses.
    // instances: what FrameBuffers::AddUploadPass returned. draws: MeshDrawList::GetSelectedDraws, until the graph has
    // been executed, as the set of the bindings. output: its contents are kept.
    void AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer, rendercore::RdgBufferId instances,
                   std::span<const MeshDraw> draws, const OutlineSettings& settings, rendercore::RdgTextureId output);

private:
    OutlinePass(const RendererContext& context, const MeshBindings& bindings, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    const MeshBindings& m_bindings;
    nvrhi::Format m_outputFormat;
    nvrhi::BindingLayoutHandle m_jumpFloodLayout;
    nvrhi::BindingLayoutHandle m_compositeLayout;
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> m_selectionPipelines{}; // By ToIndex.
    rendercore::GraphicsPipelineId m_seedPipeline = rendercore::GraphicsPipelineId::Invalid;
    rendercore::GraphicsPipelineId m_jumpFloodPipeline = rendercore::GraphicsPipelineId::Invalid;
    rendercore::GraphicsPipelineId m_compositePipeline = rendercore::GraphicsPipelineId::Invalid;
};

} // namespace reality::renderer
