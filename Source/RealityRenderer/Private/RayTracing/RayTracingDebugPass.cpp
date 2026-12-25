#include "RayTracing/RayTracingDebugPass.h"

#include "Deferred/GBuffer.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "RayTracing/RayTracingView.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/RayTracingDebugConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <ShaderLayouts/RayTracing/PrimaryRays.h>

#include <cmath>
#include <cstdint>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::RayTracing::PrimaryRays::RayTracingDebugConstants::Matches<RayTracingDebugConstants>());

// The bindings of Shaders/RayTracing/PrimaryRays.hlsl.
constexpr std::uint32_t kDepthSlot = RayTracingView::kFirstPassSlot;
constexpr std::uint32_t kTracedSlot = RayTracingView::kFirstPassSlot + 1;
constexpr std::uint32_t kPushConstantsSlot = RayTracingView::kFirstPassSlot + 2;
constexpr std::uint32_t kSourceSlot = SceneBindings::kFirstPassSlot;

constexpr std::uint32_t kGroupSize = 8; // GROUP_SIZE of the shader.
constexpr nvrhi::Format kTracedFormat = nvrhi::Format::RGBA16_FLOAT;

constexpr std::uint32_t GetGroupCount(std::uint32_t size) noexcept
{
    return (size + kGroupSize - 1) / kGroupSize;
}

} // namespace

RayTracingDebugPass::RayTracingDebugPass(const RendererContext& context, const SceneBindings& bindings,
                                         nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_bindings(bindings)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<RayTracingDebugPass> RayTracingDebugPass::Create(const RendererContext& context,
                                                                 const SceneBindings& bindings,
                                                                 nvrhi::Format outputFormat)
{
    REALITY_ASSERT(context.isRayTracing);
    std::unique_ptr<RayTracingDebugPass> pass(new RayTracingDebugPass(context, bindings, outputFormat));
    using Item = nvrhi::BindingLayoutItem;
    nvrhi::BindingLayoutDesc trace;
    trace.visibility = nvrhi::ShaderType::Compute;
    trace.addItem(Item::RayTracingAccelStruct(RayTracingView::kTlasSlot))
        .addItem(Item::StructuredBuffer_SRV(RayTracingView::kIndicesSlot))
        .addItem(Item::Texture_SRV(kDepthSlot))
        .addItem(Item::Texture_UAV(kTracedSlot))
        .addItem(Item::PushConstants(kPushConstantsSlot, sizeof(RayTracingDebugConstants)));
    pass->m_traceLayout = GpuFactory::CreateLayout(context.device, trace);
    nvrhi::BindingLayoutDesc copy;
    copy.visibility = nvrhi::ShaderType::Pixel;
    copy.addItem(Item::Texture_SRV(kSourceSlot))
        .addItem(Item::PushConstants(kPushConstantsSlot, sizeof(RayTracingDebugConstants)));
    pass->m_copyLayout = GpuFactory::CreateLayout(context.device, copy);
    if (!pass->m_traceLayout || !pass->m_copyLayout)
    {
        return nullptr;
    }

    rendercore::ComputePipelineRequest traceRequest;
    traceRequest.shader = {"RayTracing/PrimaryRays", "traceCS", nvrhi::ShaderType::Compute, {}};
    context.tables.AddLayouts(traceRequest.bindingLayouts);
    traceRequest.bindingLayouts.push_back(bindings.GetLayout());
    traceRequest.bindingLayouts.push_back(pass->m_traceLayout);
    pass->m_tracePipeline = context.pipelines.RequestNow(traceRequest);

    rendercore::GraphicsPipelineRequest copyRequest;
    copyRequest.vertexShader = {"RayTracing/PrimaryRays", "mainVS", nvrhi::ShaderType::Vertex, {}};
    copyRequest.pixelShader =
        rendercore::ShaderKey{"RayTracing/PrimaryRays", "mainPS", nvrhi::ShaderType::Pixel, {}};
    copyRequest.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    copyRequest.renderState.depthStencilState.depthTestEnable = false;
    copyRequest.renderState.depthStencilState.depthWriteEnable = false;
    context.tables.AddLayouts(copyRequest.bindingLayouts);
    copyRequest.bindingLayouts.push_back(pass->m_copyLayout);
    copyRequest.framebufferInfo.addColorFormat(outputFormat);
    pass->m_copyPipeline = context.pipelines.RequestNow(copyRequest);
    if (context.pipelines.GetStatus(pass->m_tracePipeline) != rendercore::PipelineStatus::Ready
        || context.pipelines.GetStatus(pass->m_copyPipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the debug views of ray tracing could not be created");
        return nullptr;
    }
    return pass;
}

void RayTracingDebugPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                  const SceneBufferIds& sceneBuffers, const RayTracingView& rayTracing,
                                  const RelativeCamera& camera, SceneDebugView view, rendercore::RdgTextureId output)
{
    using rendercore::RdgAccess;
    REALITY_ASSERT(IsRayTracingView(view));
    REALITY_ASSERT(rayTracing.IsValid());

    RayTracingDebugConstants constants;
    constants.view = static_cast<std::uint32_t>(view);
    constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;
    constants.receiverError = rayTracing.receiverError;
    constants.coneSpread =
        2.0f / (std::abs(camera.projection[1][1]) * static_cast<float>(gbuffer.extent.height));

    rendercore::RdgTextureDesc desc;
    desc.width = gbuffer.extent.width;
    desc.height = gbuffer.extent.height;
    desc.format = kTracedFormat;
    const rendercore::RdgTextureId traced = graph.CreateTexture("Primary rays", desc);

    rendercore::RdgPassBuilder tracePass = graph.AddPass("PrimaryRays", rendercore::RdgPassKind::Compute);
    sceneBuffers.DeclareReads(tracePass, RdgAccess::NonPixelShaderRead);
    tracePass.Read(rayTracing.tlas);
    tracePass.Read(gbuffer.depth, RdgAccess::NonPixelShaderRead);
    tracePass.Write(traced, RdgAccess::Uav, rendercore::RdgLoad::Discard);
    tracePass.Execute([this, constants, rayTracing, depth = gbuffer.depth, extent = gbuffer.extent,
                       traced](const rendercore::RdgPassContext& context) {
        using SetItem = nvrhi::BindingSetItem;
        nvrhi::BindingSetDesc setDesc;
        setDesc
            .addItem(SetItem::RayTracingAccelStruct(RayTracingView::kTlasSlot,
                                                    &context.GetAccelStruct(rayTracing.tlas)))
            .addItem(SetItem::StructuredBuffer_SRV(RayTracingView::kIndicesSlot, rayTracing.indices))
            .addItem(SetItem::Texture_SRV(kDepthSlot, &context.GetTexture(depth)))
            .addItem(SetItem::Texture_UAV(kTracedSlot, &context.GetTexture(traced)))
            .addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(setDesc, *m_traceLayout);
        nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_tracePipeline);
        if (set == nullptr || pipeline == nullptr || m_bindings.Get() == nullptr)
        {
            return;
        }
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_bindings.Get());
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setComputeState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.dispatch(GetGroupCount(extent.width), GetGroupCount(extent.height));
    });

    rendercore::RdgPassBuilder copyPass = graph.AddPass("PrimaryRays.Copy", rendercore::RdgPassKind::Raster);
    copyPass.Read(traced, RdgAccess::PixelShaderRead);
    copyPass.Color({.texture = output, .load = rendercore::RdgLoad::Discard});
    copyPass.Execute([this, constants, traced](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(kSourceSlot, &context.GetTexture(traced)))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(setDesc, *m_copyLayout);
        nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(m_copyPipeline);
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
