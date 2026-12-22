#pragma once

#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <nvrhi/nvrhi.h>

#include <optional>

namespace reality::rendercore
{

// Everything that makes a graphics pipeline. Shaders go by key and not by handle, so that whoever creates the
// pipeline, which may be a worker, also loads them.
struct GraphicsPipelineRequest
{
    // The one of NVRHI with depth clip on. NVRHI has it off, and only honors that where the device can: the
    // same pipeline would draw differently on MoltenVK.
    static nvrhi::RenderState GetDefaultRenderState() noexcept
    {
        nvrhi::RenderState state;
        state.rasterState.depthClipEnable = true;
        return state;
    }

    ShaderKey vertexShader;
    std::optional<ShaderKey> pixelShader; // Nothing for depth only.

    // Null if the vertex shader fetches its own data. Strides must be multiples of 4, not zero.
    nvrhi::InputLayoutHandle inputLayout;
    nvrhi::PrimitiveType primitiveType = nvrhi::PrimitiveType::TriangleList;

    // Change its fields instead of replacing the whole rasterState, which would lose the default. Turning
    // depth clip off needs rhi::DeviceFeature::DepthClipDisable.
    nvrhi::RenderState renderState = GetDefaultRenderState();

    // In the order of their sets. rhi::BindlessTables::AddLayouts goes first, if used. Two requests are equal
    // only if they have the same layout objects: create each layout once and keep it.
    nvrhi::BindingLayoutVector bindingLayouts;

    // Formats and samples of the targets, such as RdgPassContext::GetFramebuffer().getFramebufferInfo().
    nvrhi::FramebufferInfo framebufferInfo;
};

} // namespace reality::rendercore
