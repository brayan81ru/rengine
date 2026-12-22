#pragma once

#include "ShaderTypes/EnvironmentConstants.h"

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

// Draws the environment where there is no geometry: a triangle that covers the image at the depth of infinity, 0, with
// a read-only depth test of Equal. It reads the equirectangular texture and not the filtered maps, which have less
// detail, with an explicit mip: the derivatives of u jump at the seam.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class SkyPass
{
public:
    // nullptr, with the reason logged, if something could not be created. view: FrameBuffers::GetViewBuffer.
    static std::unique_ptr<SkyPass> Create(const RendererContext& context, nvrhi::IBuffer& view);

    SkyPass(const SkyPass&) = delete;
    SkyPass& operator=(const SkyPass&) = delete;

    // Replaces sceneColor there. Declares nothing if the luminance is zero: sceneColor is already black.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const EnvironmentConstants& environment);

private:
    explicit SkyPass(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_constantsBuffer; // Volatile, EnvironmentConstants.
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingSetHandle m_set;
    rendercore::GraphicsPipelineId m_pipeline = rendercore::GraphicsPipelineId::Invalid;
    EnvironmentConstants m_constants; // Until the graph is executed.
};

} // namespace reality::renderer
