#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/RDG/RdgBufferId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <array>
#include <memory>
#include <span>

namespace nvrhi
{
class ICommandList;
class IFramebuffer;
}

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class MeshBindings;
struct GBuffer;
struct MeshDraw;
struct RendererContext;

// Draws the meshes twice: only their depth, and then the G-buffer, where each pixel is shaded once.
//
// Both passes use the same vertex shader, whose position is precise. The first one clears the depth to 0, tests with
// Greater and writes; it only has a pixel shader for masked materials, which discards. The second one does not write
// the depth nor discards: it tests with Equal in the masked variants, so that their holes stay empty, and with
// GreaterOrEqual in the others. It clears sceneColor to 0 and discards the previous contents of the other targets.
//
// Front faces are counterclockwise, as in glTF, or clockwise in mirrored instances. Depth clip is on.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class GeometryPasses
{
public:
    // It blocks until all the pipelines are created, because there is no fallback for them. nullptr, with the reason
    // logged, if one failed.
    static std::unique_ptr<GeometryPasses> Create(const RendererContext& context, const MeshBindings& bindings);

    GeometryPasses(const GeometryPasses&) = delete;
    GeometryPasses& operator=(const GeometryPasses&) = delete;

    // Without draws they only clear. draws and the set of the bindings must live until the graph has been executed.
    // instances: what FrameBuffers::AddUploadPass returned.
    void AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer, rendercore::RdgBufferId instances,
                   std::span<const MeshDraw> draws);

private:
    using Pipelines = std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount>; // By ToIndex.

    GeometryPasses(const RendererContext& context, const MeshBindings& bindings) noexcept;

    void Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, const Pipelines& pipelines,
              std::span<const MeshDraw> draws) const;

    const RendererContext& m_context;
    const MeshBindings& m_bindings;
    // Filled by Create: an object that exists has all of them.
    Pipelines m_depthPipelines{};
    Pipelines m_gbufferPipelines{};
};

} // namespace reality::renderer
