#include "Shadows/LocalShadowDebugPass.h"

#include "Deferred/GBuffer.h"
#include "ForwardPlus/LightGridView.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/DebugViewConstants.h"
#include "ShaderTypes/LightGridConstants.h"
#include "ShaderTypes/LocalShadowData.h"
#include "ShaderTypes/LocalShadowFaceData.h"
#include "ShaderTypes/PunctualLightData.h"
#include "ShaderTypes/ShadowConstants.h"
#include "ShaderTypes/ViewConstants.h"
#include "Shadows/LocalShadowView.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Shadows/LocalShadowDebug.h>

#include <cstdint>

namespace reality::renderer
{
namespace
{

namespace generated = shaderlayout::Shadows::LocalShadowDebug;
static_assert(generated::DebugViewConstants::Matches<DebugViewConstants>());
static_assert(generated::LightGridConstants::Matches<LightGridConstants>());
static_assert(generated::LocalShadowData::Matches<LocalShadowData>());
static_assert(generated::LocalShadowFaceData::Matches<LocalShadowFaceData>());
static_assert(generated::PunctualLightData::Matches<PunctualLightData>());
static_assert(generated::ShadowConstants::Matches<ShadowConstants>());
static_assert(generated::ViewConstants::Matches<ViewConstants>());

// The bindings of Shaders/Shadows/LocalShadowDebug.hlsl.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kConstantsSlot = 1;
constexpr std::uint32_t kLightGridSlot = 2;
constexpr std::uint32_t kBaseColorSlot = 3;
constexpr std::uint32_t kDepthSlot = 4;
constexpr std::uint32_t kNormalSlot = 5;
constexpr std::uint32_t kLightsSlot = 6;
constexpr std::uint32_t kCellsSlot = 7;
constexpr std::uint32_t kAtlasSlot = 8;
constexpr std::uint32_t kCeilingsSlot = 9;
constexpr std::uint32_t kShadowLightsSlot = 10;
constexpr std::uint32_t kFacesSlot = 11;
constexpr std::uint32_t kSamplerSlot = 12;
constexpr std::uint32_t kPushConstantsSlot = 13;

} // namespace

LocalShadowDebugPass::LocalShadowDebugPass(const RendererContext& context, nvrhi::IBuffer& view,
                                 nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_viewBuffer(&view)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<LocalShadowDebugPass> LocalShadowDebugPass::Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                         nvrhi::Format outputFormat)
{
    std::unique_ptr<LocalShadowDebugPass> pass(new LocalShadowDebugPass(context, view, outputFormat));
    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(false);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_pointClamp = context.samplers.Get(sampler);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kConstantsSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kLightGridSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kBaseColorSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kNormalSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kLightsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kCellsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kAtlasSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kCeilingsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kShadowLightsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kFacesSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(DebugViewConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_pointClamp || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Shadows/LocalShadowDebug", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Shadows/LocalShadowDebug", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the views of the shadows of the lights could not be created");
        return nullptr;
    }
    return pass;
}

void LocalShadowDebugPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const LightGridView& lights,
                                   const LocalShadowView& shadows, nvrhi::IBuffer& shadowConstants, SceneDebugView view,
                                   rendercore::RdgTextureId output)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT(IsLocalShadowView(view) && lights.IsValid() && shadows.IsValid());
    rendercore::RdgPassBuilder pass = graph.AddPass("LocalShadowDebug", rendercore::RdgPassKind::Raster);
    for (const rendercore::RdgTextureId texture :
         {gbuffer.baseColor, gbuffer.depth, gbuffer.normal, shadows.atlas, shadows.ceilings})
    {
        pass.Read(texture, RdgAccess::PixelShaderRead);
    }
    for (const rendercore::RdgBufferId buffer : {lights.lights, lights.cells, shadows.lights, shadows.faces})
    {
        pass.Read(buffer, RdgAccess::PixelShaderRead);
    }
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    pass.Execute([this, baseColor = gbuffer.baseColor, depth = gbuffer.depth, normal = gbuffer.normal, lights, shadows,
                  constantBuffer = nvrhi::BufferHandle(&shadowConstants),
                  view](const rendercore::RdgPassContext& context) {
        DebugViewConstants constants;
        constants.view = static_cast<std::uint32_t>(view);
        constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kConstantsSlot, constantBuffer))
            .addItem(nvrhi::BindingSetItem::ConstantBuffer(kLightGridSlot, lights.constants))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kBaseColorSlot, &context.GetTexture(baseColor)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kDepthSlot, &context.GetTexture(depth)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kNormalSlot, &context.GetTexture(normal)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kLightsSlot, &context.GetBuffer(lights.lights)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kCellsSlot, &context.GetBuffer(lights.cells)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kAtlasSlot, &context.GetTexture(shadows.atlas)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kCeilingsSlot, &context.GetTexture(shadows.ceilings)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kShadowLightsSlot, &context.GetBuffer(shadows.lights)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kFacesSlot, &context.GetBuffer(shadows.faces)))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_pointClamp))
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
