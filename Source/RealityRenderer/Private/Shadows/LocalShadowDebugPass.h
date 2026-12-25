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
struct LightGridView;
struct LocalShadowView;
struct RendererContext;

// The views of r.Debug.View about the shadows of the point and spot lights, with the functions of the image, in
// Shaders/Shadows/LocalShadows.hlsli. The first three show, in each pixel, the light with a shadow that gives it the most
// light. See SceneDebugView and docs/architecture/shadows.md for the colors.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class LocalShadowDebugPass
{
public:
    // nullptr, with the reason logged, if something could not be created. view: FrameBuffers::GetViewBuffer.
    static std::unique_ptr<LocalShadowDebugPass> Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                        nvrhi::Format outputFormat);

    LocalShadowDebugPass(const LocalShadowDebugPass&) = delete;
    LocalShadowDebugPass& operator=(const LocalShadowDebugPass&) = delete;

    // Requests its pipeline the first time. false while it is not ready, or if it failed: show the final image.
    bool Prepare();

    // After Prepare has said that it is ready.
    // In place of DebugViewPass, for the views of these shadows (asserted). lights: with the shadows of view.
    // shadowConstants: of ShadowView.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const LightGridView& lights,
                 const LocalShadowView& shadows, nvrhi::IBuffer& shadowConstants, SceneDebugView view,
                 rendercore::RdgTextureId output);

private:
    LocalShadowDebugPass(const RendererContext& context, nvrhi::IBuffer& view, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    nvrhi::Format m_outputFormat;
    nvrhi::SamplerHandle m_pointClamp;
    nvrhi::BindingLayoutHandle m_layout;
    OnDemandGraphicsPipeline m_pipeline;
};

} // namespace reality::renderer
