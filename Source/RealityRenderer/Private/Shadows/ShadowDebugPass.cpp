#include "Shadows/ShadowDebugPass.h"

#include "Deferred/GBuffer.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/DebugViewConstants.h"
#include "ShaderTypes/ShadowConstants.h"
#include "ShaderTypes/ViewConstants.h"
#include "Shadows/ShadowView.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Shadows/ShadowDebug.h>

#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Shadows::ShadowDebug::DebugViewConstants::Matches<DebugViewConstants>());
static_assert(shaderlayout::Shadows::ShadowDebug::ShadowConstants::Matches<ShadowConstants>());
static_assert(shaderlayout::Shadows::ShadowDebug::ViewConstants::Matches<ViewConstants>());

// The bindings of Shaders/Shadows/ShadowDebug.hlsl.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kConstantsSlot = 1;
constexpr std::uint32_t kBaseColorSlot = 2;
constexpr std::uint32_t kDepthSlot = 3;
constexpr std::uint32_t kMaskSlot = 4;
constexpr std::uint32_t kNormalSlot = 5;
constexpr std::uint32_t kMapsSlot = 6;
constexpr std::uint32_t kSamplerSlot = 7;
constexpr std::uint32_t kCeilingsSlot = 8;
constexpr std::uint32_t kComposedMapsSlot = 9;
constexpr std::uint32_t kPushConstantsSlot = 10;

} // namespace

ShadowDebugPass::ShadowDebugPass(const RendererContext& context, nvrhi::IBuffer& view,
                                 nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_viewBuffer(&view)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<ShadowDebugPass> ShadowDebugPass::Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                         nvrhi::Format outputFormat)
{
    std::unique_ptr<ShadowDebugPass> pass(new ShadowDebugPass(context, view, outputFormat));
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(false);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_pointClamp = context.samplers.Get(sampler);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kConstantsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kBaseColorSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kMaskSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kNormalSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kCeilingsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kComposedMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(DebugViewConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_pointClamp || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Shadows/ShadowDebug", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Shadows/ShadowDebug", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the views of the shadows could not be created");
        return nullptr;
    }
    return pass;
}

void ShadowDebugPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const ShadowView& shadows,
                              rendercore::RdgTextureId mask, SceneDebugView view, rendercore::RdgTextureId output)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT(IsShadowView(view) && shadows.IsValid());
    rendercore::RdgPassBuilder pass = graph.AddPass("ShadowDebug", rendercore::RdgPassKind::Raster);
    pass.Read(gbuffer.baseColor, RdgAccess::PixelShaderRead)
        .Read(gbuffer.depth, RdgAccess::PixelShaderRead)
        .Read(gbuffer.normal, RdgAccess::PixelShaderRead)
        .Read(shadows.fixedMaps, RdgAccess::PixelShaderRead)
        .Read(shadows.composedMaps, RdgAccess::PixelShaderRead)
        .Read(shadows.ceilings, RdgAccess::PixelShaderRead)
        .Read(mask, RdgAccess::PixelShaderRead);
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    pass.Execute([this, baseColor = gbuffer.baseColor, depth = gbuffer.depth, normal = gbuffer.normal, mask, view,
                  shadows](const rendercore::RdgPassContext& context) {
        DebugViewConstants constants;
        constants.view = static_cast<std::uint32_t>(view);
        constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kConstantsSlot, shadows.constants))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kBaseColorSlot, &context.GetTexture(baseColor)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kDepthSlot, &context.GetTexture(depth)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kMaskSlot, &context.GetTexture(mask)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kNormalSlot, &context.GetTexture(normal)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kMapsSlot, &context.GetTexture(shadows.fixedMaps)))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_pointClamp))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kCeilingsSlot, &context.GetTexture(shadows.ceilings)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kComposedMapsSlot, &context.GetTexture(shadows.composedMaps)))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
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
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setGraphicsState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
}

} // namespace reality::renderer
