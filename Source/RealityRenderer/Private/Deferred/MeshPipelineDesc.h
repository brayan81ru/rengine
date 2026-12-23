#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <nvrhi/nvrhi.h>

#include <optional>
#include <string>

namespace reality::renderer
{

// What a raster pass decides of the pipelines of one variant. See IndirectMeshPass, which decides the rest: the entry
// points of the vertices, the layouts, the culling and the front faces.
struct MeshPipelineDesc
{
    MeshPipelineVariant variant;
    std::string vertexShader; // core::ShaderBaseDesc::m_vertexShader.
    std::optional<rendercore::ShaderKey> pixelShader; // Nothing for depth only.
    nvrhi::RenderState renderState = rendercore::GraphicsPipelineRequest::GetDefaultRenderState();
    nvrhi::FramebufferInfo framebufferInfo;
    // Also if the variant is not two-sided: the shadows, see ShadowDepthPass. The pixel shader must not depend on which
    // one is the front: all of them count as counterclockwise.
    bool isDrawingBothFaces = false;
};

} // namespace reality::renderer
