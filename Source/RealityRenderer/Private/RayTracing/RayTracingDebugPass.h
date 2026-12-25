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

class SceneBindings;
struct GBuffer;
struct RayTracingView;
struct RelativeCamera;
struct RendererContext;
struct SceneBufferIds;

// The views of r.Debug.View that trace a ray from the camera through the center of each pixel, to compare what the rays see
// with the G-buffer. See SceneDebugView for the colors. Shaders/RayTracing/PrimaryRays.hlsl.
//
// They reject what raster does not draw: submeshes that blend, holes of masked materials, the back faces of those of one
// side, and what is before the near plane. So these rays have RAY_FLAG_FORCE_NON_OPAQUE, and every triangle is a candidate:
// it is slow, and only for these views.
//
// Two passes: Compute, because the barriers of a TLAS do not cover pixel shaders, into a transient texture; and Raster, which
// copies it to the output.
//
// Ownership: SceneRenderer, which only has it with a RayTracingScene. Threads: the Render Thread.
class RayTracingDebugPass
{
public:
    // Requires RendererContext::isRayTracing (asserted). nullptr, with the reason logged, if something could not be created:
    // the renderer continues without these views. The pipelines are not requested until they are used.
    // bindings: must outlive it.
    static std::unique_ptr<RayTracingDebugPass> Create(const RendererContext& context, const SceneBindings& bindings,
                                                       nvrhi::Format outputFormat);

    RayTracingDebugPass(const RayTracingDebugPass&) = delete;
    RayTracingDebugPass& operator=(const RayTracingDebugPass&) = delete;

    // Requests its pipelines the first time. false while they are not ready, or if one failed: show the final image.
    bool Prepare();

    // After Prepare has said that they are ready.
    // In place of DebugViewPass, for the views of IsRayTracingView (asserted). gbuffer: already with its geometry.
    // sceneBuffers and rayTracing: valid (asserted).
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const SceneBufferIds& sceneBuffers,
                 const RayTracingView& rayTracing, const RelativeCamera& camera, SceneDebugView view,
                 rendercore::RdgTextureId output);

private:
    RayTracingDebugPass(const RendererContext& context, const SceneBindings& bindings,
                        nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::Format m_outputFormat;
    nvrhi::BindingLayoutHandle m_traceLayout;
    nvrhi::BindingLayoutHandle m_copyLayout;
    OnDemandComputePipeline m_tracePipeline;
    OnDemandGraphicsPipeline m_copyPipeline;
};

} // namespace reality::renderer
