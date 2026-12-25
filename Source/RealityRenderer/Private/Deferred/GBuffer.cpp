#include "Deferred/GBuffer.h"

#include "RendererLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

namespace reality::renderer
{

GBuffer GBuffer::Create(rendercore::RenderGraph& graph, rhi::Extent2D extent)
{
    rendercore::RdgTextureDesc desc;
    desc.width = extent.width;
    desc.height = extent.height;
    const auto create = [&](const char* name, nvrhi::Format format) {
        desc.format = format;
        return graph.CreateTexture(name, desc);
    };
    GBuffer gbuffer;
    gbuffer.extent = extent;
    gbuffer.baseColor = create("GBuffer.BaseColor", kBaseColorFormat);
    gbuffer.normal = create("GBuffer.Normal", kNormalFormat);
    gbuffer.surface = create("GBuffer.Surface", kSurfaceFormat);
    gbuffer.depth = create("SceneDepth", kDepthFormat);
    gbuffer.sceneColor = create("SceneColor", kSceneColorFormat);
    gbuffer.velocity = create("SceneVelocity", kVelocityFormat);
    return gbuffer;
}

nvrhi::FramebufferInfo GBuffer::GetFramebufferInfo()
{
    return nvrhi::FramebufferInfo()
        .addColorFormat(kBaseColorFormat)
        .addColorFormat(kNormalFormat)
        .addColorFormat(kSurfaceFormat)
        .addColorFormat(kSceneColorFormat)
        .addColorFormat(kVelocityFormat)
        .setDepthFormat(kDepthFormat);
}

bool GBuffer::IsSupported(const rhi::Device& device)
{
    using nvrhi::FormatSupport;
    bool isSupported = true;
    for (const nvrhi::Format format :
         {kBaseColorFormat, kNormalFormat, kSurfaceFormat, kDepthFormat, kSceneColorFormat})
    {
        const FormatSupport needed = FormatSupport::Texture | FormatSupport::ShaderLoad
            | (format == kDepthFormat ? FormatSupport::DepthStencil : FormatSupport::RenderTarget);
        if ((device.GetNvrhi().queryFormatSupport(format) & needed) != needed)
        {
            REALITY_LOG(LogRenderer, Error, "The device cannot draw to and sample {}, which the G-buffer needs",
                        nvrhi::getFormatInfo(format).name);
            isSupported = false;
        }
    }
    return isSupported;
}

} // namespace reality::renderer
