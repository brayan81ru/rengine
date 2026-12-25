#pragma once

#include "Resources/OnDemandPipeline.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>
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
struct ShadowView;

// The views of r.Debug.View about the shadows of the Sun, over the base color. They call the functions of the image, in
// Shaders/Shadows/CascadedShadows.hlsli, so they show what it really does. See
// docs/architecture/shadows.md for the colors:
// - ShadowCascades: the cascade of each pixel, blended where the image blends.
// - ShadowTexels: the texels of that cascade, as a chessboard fixed to the world.
// - ShadowPenumbra: the radius of PCSS in texels, and where it is limited by MinRadius or MaxRadius. With the
//   other filters there is none: black where there is shadow.
// - ShadowVisibility: ShadowMaskPass.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class ShadowDebugPass
{
public:
    // nullptr, with the reason logged, if something could not be created. view: FrameBuffers::GetViewBuffer.
    static std::unique_ptr<ShadowDebugPass> Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                   nvrhi::Format outputFormat);

    ShadowDebugPass(const ShadowDebugPass&) = delete;
    ShadowDebugPass& operator=(const ShadowDebugPass&) = delete;

    // Requests its pipeline the first time. false while it is not ready, or if it failed: show the final image.
    bool Prepare();

    // After Prepare has said that it is ready.
    // In place of DebugViewPass, for the views of the shadows (asserted). mask: of ShadowMaskPass.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const ShadowView& shadows,
                 rendercore::RdgTextureId mask, SceneDebugView view, rendercore::RdgTextureId output);

private:
    ShadowDebugPass(const RendererContext& context, nvrhi::IBuffer& view, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    nvrhi::Format m_outputFormat;
    nvrhi::SamplerHandle m_pointClamp;
    nvrhi::BindingLayoutHandle m_layout;
    OnDemandGraphicsPipeline m_pipeline;
};

} // namespace reality::renderer
