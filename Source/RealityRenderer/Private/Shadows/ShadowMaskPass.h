#pragma once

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

struct GBuffer;
struct RendererContext;
struct ShadowView;

// How much of the disc of the Sun each pixel of the G-buffer sees: 0 none, 1 all of it. LightingPass multiplies the light of
// LightingConstants::shadowedDirectionalLight by it, whoever made it: the Ticket 10.3 gives a texture with the same
// meaning, traced with rays, and neither the lighting nor its shaders change.
//
// Translucent surfaces are not in the G-buffer: ForwardPass reads the cascades itself, with the same functions of
// Shaders/Shadows/CascadedShadows.hlsli.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class ShadowMaskPass
{
public:
    // Vulkan requires that every device can draw to and sample it.
    static constexpr nvrhi::Format kFormat = nvrhi::Format::R16_FLOAT;

    // nullptr, with the reason logged, if something could not be created. It blocks until the pipeline is ready.
    // view: FrameBuffers::GetViewBuffer.
    static std::unique_ptr<ShadowMaskPass> Create(const RendererContext& context, nvrhi::IBuffer& view);

    ShadowMaskPass(const ShadowMaskPass&) = delete;
    ShadowMaskPass& operator=(const ShadowMaskPass&) = delete;

    // At most once for each graph, after the G-buffer. The texture has its size. The sky, which nobody lights, keeps the 1
    // of the clear. shadows: valid (asserted); without cascades, it is only cleared.
    rendercore::RdgTextureId AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const ShadowView& shadows);

private:
    ShadowMaskPass(const RendererContext& context, nvrhi::IBuffer& view) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    nvrhi::SamplerHandle m_pointClamp;
    nvrhi::BindingLayoutHandle m_layout; // Its set comes from the BindingSetCache.
    rendercore::GraphicsPipelineId m_pipeline = rendercore::GraphicsPipelineId::Invalid;
};

} // namespace reality::renderer
