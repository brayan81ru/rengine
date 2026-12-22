#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>

#include <array>
#include <span>

namespace nvrhi
{
class ICommandList;
class IFramebuffer;
}

namespace reality::renderer
{

class MeshBindings;
struct MeshDraw;
struct RendererContext;

// What every raster pass that draws a list of meshes shares, with the shaders of Shaders/GBuffer/Mesh.hlsl.
//
// Stateless. Threads: the Render Thread.
class MeshPass
{
public:
    using Pipelines = std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount>; // By ToIndex.

    MeshPass() = delete;

    // The vertex shader, the layouts, the culling and the front faces of a variant. The rest is of whoever calls.
    static rendercore::GraphicsPipelineRequest MakeRequest(const RendererContext& context, const MeshBindings& bindings,
                                                           const MeshPipelineVariant& variant);

    // For a pass that writes only the depth, which starts at 0: the nearest, with the holes of masked materials. Two
    // passes that use it get exactly the same depth. Without the format of the target.
    static rendercore::GraphicsPipelineRequest MakeDepthRequest(const RendererContext& context,
                                                                const MeshBindings& bindings,
                                                                const MeshPipelineVariant& variant);

    // Records the draws in the whole of the framebuffer. Nothing if the bindings have no set.
    static void Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, const RendererContext& context,
                     const MeshBindings& bindings, const Pipelines& pipelines, std::span<const MeshDraw> draws);
};

} // namespace reality::renderer
