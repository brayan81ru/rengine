#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <nvrhi/nvrhi.h>

#include <optional>

namespace reality::renderer
{

// What a raster pass decides of the pipelines of one variant. See IndirectMeshPass, which decides the rest: the shaders
// of the vertices, the layouts, the culling and the front faces.
struct MeshPipelineDesc
{
    MeshPipelineVariant variant;
    std::optional<rendercore::ShaderKey> pixelShader; // Nothing for depth only.
    nvrhi::RenderState renderState = rendercore::GraphicsPipelineRequest::GetDefaultRenderState();
    nvrhi::FramebufferInfo framebufferInfo;
};

} // namespace reality::renderer
