#include "Deferred/DebugViewPass.h"

#include "Deferred/GBuffer.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/DebugViewConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/GBuffer/DebugView.h>

#include <array>
#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::DebugView::DebugViewConstants::Matches<DebugViewConstants>());

// The bindings of Shaders/GBuffer/DebugView.hlsl: the textures of the G-buffer, from 0.
constexpr std::uint32_t kTextureCount = 6;
constexpr std::uint32_t kPushConstantsSlot = kTextureCount;

std::array<rendercore::RdgTextureId, kTextureCount> GetTextures(const GBuffer& gbuffer) noexcept
{
    return {gbuffer.baseColor, gbuffer.normal, gbuffer.surface, gbuffer.depth, gbuffer.sceneColor, gbuffer.velocity};
}

} // namespace

DebugViewPass::DebugViewPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<DebugViewPass> DebugViewPass::Create(const RendererContext& context, nvrhi::Format outputFormat)
{
    std::unique_ptr<DebugViewPass> pass(new DebugViewPass(context, outputFormat));
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    for (std::uint32_t slot = 0; slot < kTextureCount; ++slot)
    {
        desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(slot));
    }
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(DebugViewConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"GBuffer/DebugView", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"GBuffer/DebugView", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the debug views could not be created");
        return nullptr;
    }
    return pass;
}

void DebugViewPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, SceneDebugView view,
                            rendercore::RdgTextureId output)
{
    REALITY_ASSERT(view > SceneDebugView::None && view < SceneDebugView::Count);

    rendercore::RdgPassBuilder pass = graph.AddPass("DebugView", rendercore::RdgPassKind::Raster);
    for (const rendercore::RdgTextureId texture : GetTextures(gbuffer))
    {
        pass.Read(texture, rendercore::RdgAccess::PixelShaderRead);
    }
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    pass.Execute([this, gbuffer, view](const rendercore::RdgPassContext& context) {
        DebugViewConstants constants;
        constants.view = static_cast<std::uint32_t>(view);
        constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

        nvrhi::BindingSetDesc desc;
        std::uint32_t slot = 0;
        for (const rendercore::RdgTextureId texture : GetTextures(gbuffer))
        {
            desc.addItem(nvrhi::BindingSetItem::Texture_SRV(slot++, &context.GetTexture(texture)));
        }
        desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
        if (set == nullptr || pipeline == nullptr)
        {
            return;
        }

        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setGraphicsState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
}

} // namespace reality::renderer
