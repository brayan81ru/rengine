#pragma once

#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <nvrhi/nvrhi.h>

#include <optional>

namespace reality::rendercore
{

// Everything that makes a pipeline with a mesh shader. Only for devices with rhi::DeviceFeature::MeshShader: whoever
// requests it checks that first and has another way to draw. See GraphicsPipelineRequest, whose rules apply.
//
// NVRHI does not set the state of the depth clip in these pipelines, so it is always on, the default of Vulkan and of the
// engine: a request that turns it off fails.
//
// Call clearState between a dispatch and a meshlet draw of the same command list: NVRHI compares the bindings of the
// draw with those of the dispatch and, if they are the same, binds none, which hangs the GPU. RdgExecutor does it
// between groups; a pass that does both in its function does it itself. A binding layout with AllGraphics does not
// reach the task and mesh shaders: use All or their stages.
struct MeshletPipelineRequest
{
    std::optional<ShaderKey> amplificationShader; // The task shader of Vulkan.
    ShaderKey meshShader;
    std::optional<ShaderKey> pixelShader; // Nothing for depth only.

    // Of the output of the mesh shader: a list of triangles, lines or points.
    nvrhi::PrimitiveType primitiveType = nvrhi::PrimitiveType::TriangleList;

    nvrhi::RenderState renderState = GraphicsPipelineRequest::GetDefaultRenderState();
    nvrhi::BindingLayoutVector bindingLayouts;
    nvrhi::FramebufferInfo framebufferInfo;
};

} // namespace reality::rendercore
