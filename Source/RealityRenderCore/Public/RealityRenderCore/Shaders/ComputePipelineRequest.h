#pragma once

#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{

// Everything that makes a compute pipeline. See GraphicsPipelineRequest.
struct ComputePipelineRequest
{
    ShaderKey shader;
    nvrhi::BindingLayoutVector bindingLayouts;
};

} // namespace reality::rendercore
