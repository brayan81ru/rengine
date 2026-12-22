#pragma once

#include "Resources/DynamicBuffer.h"
#include "ShaderTypes/GizmoConstants.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class GizmoDrawList;
struct RendererContext;

// Draws the debug primitives over the output, after the tone mapping: first the triangles and then the lines.
//
// Without vertex buffers: the shaders read the elements by SV_VertexID. A line is a rectangle that faces the screen,
// with a margin of one pixel; the pixel shader measures the distance to the segment, in pixels, so the ends are round,
// the joints have no gaps, and the edge has its antialiasing. The vertex shader cuts the segment at the near plane
// before projecting it.
//
// The depth of the scene is a texture and not the target of the pass: that is how one draw can hide, dim or ignore,
// and how the output may have another size while the window changes. A pixel is hidden if
//   depth(primitive) * (1 + depthBias) < depth(scene)
// because depth is reversed: nearPlane / distance.
//
// Bindings, with every offset 0, of Shaders/Gizmos/Gizmo.hlsli:
//   0  ConstantBuffer<ViewConstants>
//   1  StructuredBuffer<GizmoLineData>, or <GizmoTriangleData>
//   2  Texture2D<float>, the depth of the scene
//   -  push constants, GizmoConstants (slot 3 for NVRHI)
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class GizmoPass
{
public:
    // view: the one of FrameBuffers. nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<GizmoPass> Create(const RendererContext& context, nvrhi::IBuffer& view,
                                             nvrhi::Format outputFormat);

    GizmoPass(const GizmoPass&) = delete;
    GizmoPass& operator=(const GizmoPass&) = delete;

    // Reads the r.DebugDraw.* CVars. Nothing is declared if there is nothing to draw. draws: until the graph has been
    // executed. sceneDepth: GBuffer::depth. output: its contents are kept.
    void AddPass(rendercore::RenderGraph& graph, const GizmoDrawList& draws, rendercore::RdgTextureId sceneDepth,
                 rendercore::RdgTextureId output);

private:
    GizmoPass(const RendererContext& context, nvrhi::IBuffer& view, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    nvrhi::Format m_outputFormat;
    std::unique_ptr<DynamicBuffer> m_lines;
    std::unique_ptr<DynamicBuffer> m_triangles;
    nvrhi::BindingLayoutHandle m_layout;
    rendercore::GraphicsPipelineId m_linePipeline = rendercore::GraphicsPipelineId::Invalid;
    rendercore::GraphicsPipelineId m_trianglePipeline = rendercore::GraphicsPipelineId::Invalid;
    GizmoConstants m_constants; // Until the graph is executed.
};

} // namespace reality::renderer
