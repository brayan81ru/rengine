#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct GBuffer;
struct RendererContext;

// Shows a channel of the G-buffer in the output, instead of the lighting and the tone mapping. See SceneDebugView.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class DebugViewPass
{
public:
    // nullptr, with the reason logged, if the pipeline could not be created.
    static std::unique_ptr<DebugViewPass> Create(const RendererContext& context, nvrhi::Format outputFormat);

    DebugViewPass(const DebugViewPass&) = delete;
    DebugViewPass& operator=(const DebugViewPass&) = delete;

    // view: neither None nor Count (asserted). After DeferredGeometry, and before anything else writes sceneColor.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, SceneDebugView view,
                 rendercore::RdgTextureId output);

private:
    DebugViewPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::Format m_outputFormat;
    nvrhi::BindingLayoutHandle m_layout;
    rendercore::GraphicsPipelineId m_pipeline = rendercore::GraphicsPipelineId::Invalid;
};

} // namespace reality::renderer
