#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderer/Renderer/TonemapMode.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;

// Writes the color of the scene, which already has the exposure, in the output. The simplest tone mapping that keeps
// the colors, until the final ones exist.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class TonemapPass
{
public:
    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<TonemapPass> Create(const RendererContext& context, nvrhi::Format outputFormat);

    TonemapPass(const TonemapPass&) = delete;
    TonemapPass& operator=(const TonemapPass&) = delete;

    // mode: not Count (asserted). Scales the image if the output has another size.
    void AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId sceneColor, TonemapMode mode,
                 rendercore::RdgTextureId output);

private:
    TonemapPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::Format m_outputFormat;
    nvrhi::SamplerHandle m_linearClamp;
    nvrhi::BindingLayoutHandle m_layout;
    rendercore::GraphicsPipelineId m_pipeline = rendercore::GraphicsPipelineId::Invalid;
};

} // namespace reality::renderer
