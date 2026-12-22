#include "Tonemap/TonemapPass.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/TonemapConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Tonemap/Tonemap.h>

#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Tonemap::Tonemap::TonemapConstants::Matches<TonemapConstants>());

// The bindings of Shaders/Tonemap/Tonemap.hlsl.
constexpr std::uint32_t kSceneColorSlot = 0;
constexpr std::uint32_t kSamplerSlot = 1;
constexpr std::uint32_t kPushConstantsSlot = 2;

} // namespace

TonemapPass::TonemapPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<TonemapPass> TonemapPass::Create(const RendererContext& context, nvrhi::Format outputFormat)
{
    std::unique_ptr<TonemapPass> pass(new TonemapPass(context, outputFormat));

    nvrhi::SamplerDesc sampler;
    sampler.setAllFilters(true);
    sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    pass->m_linearClamp = context.samplers.Get(sampler);

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Pixel;
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kSceneColorSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(TonemapConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_linearClamp || !pass->m_layout)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the tone mapping could not be created");
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Tonemap/Tonemap", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Tonemap/Tonemap", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the tone mapping could not be created");
        return nullptr;
    }
    return pass;
}

void TonemapPass::AddPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId sceneColor, TonemapMode mode,
                          rendercore::RdgTextureId output)
{
    REALITY_ASSERT(mode >= TonemapMode::Linear && mode < TonemapMode::Count);

    rendercore::RdgPassBuilder pass = graph.AddPass("Tonemap", rendercore::RdgPassKind::Raster);
    pass.Read(sceneColor, rendercore::RdgAccess::PixelShaderRead);
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    pass.Execute([this, sceneColor, mode](const rendercore::RdgPassContext& context) {
        TonemapConstants constants;
        constants.mode = static_cast<std::uint32_t>(mode);
        constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kSceneColorSlot, &context.GetTexture(sceneColor)))
            .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, m_linearClamp))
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
