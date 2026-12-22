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
