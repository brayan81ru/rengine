#include "Environment/SkyPass.h"

#include "Deferred/GBuffer.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Environment/Sky.h>

#include <nvrhi/utils.h>

#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Environment::Sky::ViewConstants::Matches<ViewConstants>());
static_assert(shaderlayout::Environment::Sky::EnvironmentConstants::Matches<EnvironmentConstants>());

// The bindings of Shaders/Environment/Sky.hlsl.
constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kEnvironmentSlot = 1;
constexpr std::uint32_t kSamplerSlot = 2;

} // namespace

SkyPass::SkyPass(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<SkyPass> SkyPass::Create(const RendererContext& context, nvrhi::IBuffer& view)
{
    std::unique_ptr<SkyPass> pass(new SkyPass(context));
    pass->m_constantsBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(EnvironmentConstants)), "Sky",
                                                       rhi::FramesInFlight::kMaxCount + 1));

    nvrhi::SamplerDesc samplerDesc;
    samplerDesc.setAllFilters(true);
    samplerDesc.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    samplerDesc.setAddressU(nvrhi::SamplerAddressMode::Wrap);
    const nvrhi::SamplerHandle sampler = context.samplers.Get(samplerDesc);

    nvrhi::BindingLayoutDesc layout;
    layout.visibility = nvrhi::ShaderType::Pixel;
    layout.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kEnvironmentSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplerSlot));
    pass->m_layout = GpuFactory::CreateLayout(context.device, layout);
    if (!pass->m_constantsBuffer || !sampler || !pass->m_layout)
    {
        REALITY_LOG(LogRenderer, Error, "The resources of the sky could not be created");
        return nullptr;
    }

    nvrhi::BindingSetDesc set;
    set.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, &view))
        .addItem(nvrhi::BindingSetItem::ConstantBuffer(kEnvironmentSlot, pass->m_constantsBuffer))
        .addItem(nvrhi::BindingSetItem::Sampler(kSamplerSlot, sampler));
    pass->m_set = GpuFactory::CreateSet(context.device, set, *pass->m_layout);
    if (!pass->m_set)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Environment/Sky", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"Environment/Sky", "mainPS", nvrhi::ShaderType::Pixel, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Equal;
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(GBuffer::kSceneColorFormat).setDepthFormat(GBuffer::kDepthFormat);
    pass->m_pipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(pass->m_pipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the sky could not be created");
        return nullptr;
    }
    return pass;
}

void SkyPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const EnvironmentConstants& environment)
{
    if (environment.luminance == glm::vec3(0.0f))
    {
        return;
    }
    m_constants = environment;

    // The same targets as the lighting, so that both are in one render pass.
    rendercore::RdgPassBuilder pass = graph.AddPass("Sky", rendercore::RdgPassKind::Raster);
    pass.Color({.texture = gbuffer.sceneColor, .load = rendercore::RdgLoad::Keep});
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this](const rendercore::RdgPassContext& context) {
        nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(m_pipeline);
        if (pipeline == nullptr)
        {
            return;
        }
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_constantsBuffer, &m_constants, sizeof(m_constants));
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_set);
        commands.setGraphicsState(state);
        commands.draw(nvrhi::DrawArguments().setVertexCount(3));
    });
}

} // namespace reality::renderer
