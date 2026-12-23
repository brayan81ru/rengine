#include "Shadows/ShadowMaskPass.h"

#include "Deferred/GBuffer.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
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
#include <ShaderLayouts/Shadows/ShadowMask.h>

#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Shadows::ShadowMask::ViewConstants::Matches<ViewConstants>());

// The bindings of Shaders/Shadows/ShadowMask.hlsl.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kConstantsSlot = 1;
constexpr std::uint32_t kNormalSlot = 2;
constexpr std::uint32_t kDepthSlot = 3;
constexpr std::uint32_t kMapsSlot = 4;
constexpr std::uint32_t kSamplerSlot = 5;
constexpr std::uint32_t kCeilingsSlot = 6;
constexpr std::uint32_t kComposedMapsSlot = 7;

} // namespace

ShadowMaskPass::ShadowMaskPass(const RendererContext& context, nvrhi::IBuffer& view) noexcept
    : m_context(context)
    , m_viewBuffer(&view)
{
}

std::unique_ptr<ShadowMaskPass> ShadowMaskPass::Create(const RendererContext& context, nvrhi::IBuffer& view)
{
    std::unique_ptr<ShadowMaskPass> pass(new ShadowMaskPass(context, view));
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(false);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_pointClamp = context.samplers.Get(sampler);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kConstantsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kNormalSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kCeilingsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kComposedMapsSlot));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_pointClamp || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Shadows/ShadowMask", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Shadows/ShadowMask", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    // As LightingPass: only where there is geometry.
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Less;
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(kFormat).setDepthFormat(GBuffer::kDepthFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the shadow mask could not be created");
        return nullptr;
    }
    return pass;
}

rendercore::RdgTextureId ShadowMaskPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                                 const ShadowView& shadows)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT(shadows.IsValid());
    rendercore::RdgTextureDesc desc;
    desc.width = gbuffer.extent.width;
    desc.height = gbuffer.extent.height;
    desc.format = kFormat;
    const rendercore::RdgTextureId mask = graph.CreateTexture("ShadowMask", desc);

    rendercore::RdgPassBuilder pass = graph.AddPass("ShadowMask", rendercore::RdgPassKind::Raster);
    pass.Color({.texture = mask, .load = rendercore::RdgLoad::Clear, .clearColor = nvrhi::Color(1.0f)});
    if (!shadows.hasShadows)
    {
        pass.Execute([](const rendercore::RdgPassContext&) {});
        return mask;
    }
    pass.Read(gbuffer.normal, RdgAccess::PixelShaderRead)
        .Read(gbuffer.depth, RdgAccess::PixelShaderRead)
        .Read(shadows.fixedMaps, RdgAccess::PixelShaderRead)
        .Read(shadows.composedMaps, RdgAccess::PixelShaderRead)
        .Read(shadows.ceilings, RdgAccess::PixelShaderRead);
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this, normal = gbuffer.normal, depth = gbuffer.depth,
                  shadows](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kConstantsSlot, shadows.constants))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kNormalSlot, &context.GetTexture(normal)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kDepthSlot, &context.GetTexture(depth)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kMapsSlot, &context.GetTexture(shadows.fixedMaps)))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_pointClamp))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kCeilingsSlot, &context.GetTexture(shadows.ceilings)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kComposedMapsSlot, &context.GetTexture(shadows.composedMaps)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(setDesc, *m_layout);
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
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
    return mask;
}

} // namespace reality::renderer
