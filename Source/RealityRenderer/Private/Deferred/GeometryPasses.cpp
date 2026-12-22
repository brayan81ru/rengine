#include "Deferred/GeometryPasses.h"

#include "Deferred/GBuffer.h"
#include "Deferred/MeshBindings.h"
#include "Deferred/MeshDraw.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

namespace reality::renderer
{
namespace
{

rendercore::ShaderKey GetShader(const char* entry, nvrhi::ShaderType stage)
{
    return {"GBuffer/Mesh", entry, stage, {}};
}

rendercore::GraphicsPipelineRequest MakeRequest(const RendererContext& context, const MeshBindings& bindings,
                                                const MeshPipelineVariant& variant)
{
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = GetShader("mainVS", nvrhi::ShaderType::Vertex);
    nvrhi::RasterState& raster = request.renderState.rasterState;
    raster.cullMode = variant.isTwoSided ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back;
    raster.frontCounterClockwise = !variant.isMirrored;
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(bindings.GetLayout());
    return request;
}

} // namespace

GeometryPasses::GeometryPasses(const RendererContext& context, const MeshBindings& bindings) noexcept
    : m_context(context)
    , m_bindings(bindings)
{
}

std::unique_ptr<GeometryPasses> GeometryPasses::Create(const RendererContext& context, const MeshBindings& bindings)
{
    std::unique_ptr<GeometryPasses> passes(new GeometryPasses(context, bindings));
    rendercore::PipelineLibrary& pipelines = context.pipelines;
    bool isReady = true;
    const auto request = [&](const rendercore::GraphicsPipelineRequest& description) {
        const rendercore::GraphicsPipelineId id = pipelines.RequestNow(description);
        isReady = isReady && pipelines.GetStatus(id) == rendercore::PipelineStatus::Ready;
        return id;
    };
    for (const bool isMasked : {false, true})
    {
        for (const bool isTwoSided : {false, true})
        {
            for (const bool isMirrored : {false, true})
            {
                const MeshPipelineVariant variant{isMasked, isTwoSided, isMirrored};

                // Depth is reversed: the nearest is the greatest.
                rendercore::GraphicsPipelineRequest depth = MakeRequest(context, bindings, variant);
                if (isMasked)
                {
                    depth.pixelShader = GetShader("maskedPS", nvrhi::ShaderType::Pixel);
                }
                depth.renderState.depthStencilState.depthTestEnable = true;
                depth.renderState.depthStencilState.depthWriteEnable = true;
                depth.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
                depth.framebufferInfo.setDepthFormat(GBuffer::kDepthFormat);
                passes->m_depthPipelines[variant.ToIndex()] = request(depth);

                rendercore::GraphicsPipelineRequest gbuffer = MakeRequest(context, bindings, variant);
                gbuffer.pixelShader = GetShader("gbufferPS", nvrhi::ShaderType::Pixel);
                gbuffer.renderState.depthStencilState.depthTestEnable = true;
                gbuffer.renderState.depthStencilState.depthWriteEnable = false;
                // Where a masked material was discarded, the depth is that of what is behind, which GreaterOrEqual
                // accepts: the hole would be drawn. Equal is what discards without discarding again. In the rest,
                // where every pixel wrote its depth, both are the same.
                gbuffer.renderState.depthStencilState.depthFunc =
                    isMasked ? nvrhi::ComparisonFunc::Equal : nvrhi::ComparisonFunc::GreaterOrEqual;
                gbuffer.framebufferInfo = GBuffer::GetFramebufferInfo();
                passes->m_gbufferPipelines[variant.ToIndex()] = request(gbuffer);
            }
        }
    }
    if (!isReady)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the geometry passes could not be created");
        return nullptr;
    }
    return passes;
}

void GeometryPasses::AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                               rendercore::RdgBufferId instances, std::span<const MeshDraw> draws)
{
    using rendercore::RdgLoad;
    const auto readInstances = [&](rendercore::RdgPassBuilder& pass) {
        if (instances != rendercore::RdgBufferId::Invalid)
        {
            pass.Read(instances, rendercore::RdgAccess::NonPixelShaderRead);
        }
    };

    rendercore::RdgPassBuilder depth = graph.AddPass("DepthPrepass", rendercore::RdgPassKind::Raster);
    readInstances(depth);
    depth.Depth({.texture = gbuffer.depth, .load = RdgLoad::Clear, .clearDepth = 0.0f});
    depth.Execute([this, draws](const rendercore::RdgPassContext& context) {
        Draw(context.GetCommandList(), context.GetFramebuffer(), m_depthPipelines, draws);
    });

    rendercore::RdgPassBuilder base = graph.AddPass("GBuffer", rendercore::RdgPassKind::Raster);
    readInstances(base);
    base.Color({.texture = gbuffer.baseColor, .load = RdgLoad::Discard});
    base.Color({.texture = gbuffer.normal, .load = RdgLoad::Discard});
    base.Color({.texture = gbuffer.surface, .load = RdgLoad::Discard});
    base.Color({.texture = gbuffer.sceneColor, .load = RdgLoad::Clear, .clearColor = nvrhi::Color(0.0f)});
    base.Depth({.texture = gbuffer.depth, .load = RdgLoad::Keep, .isReadOnly = true});
    base.Execute([this, draws](const rendercore::RdgPassContext& context) {
        Draw(context.GetCommandList(), context.GetFramebuffer(), m_gbufferPipelines, draws);
    });
}

void GeometryPasses::Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, const Pipelines& pipelines,
                          std::span<const MeshDraw> draws) const
{
    if (draws.empty() || m_bindings.Get() == nullptr)
    {
        return;
    }
    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    m_context.tables.AddSets(state.bindings);
    state.bindings.push_back(m_bindings.Get());

    for (const MeshDraw& draw : draws)
    {
        nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(pipelines[draw.variant.ToIndex()]);
        if (pipeline == nullptr)
        {
            continue;
        }
        if (state.pipeline != pipeline || state.indexBuffer.buffer != draw.indexBuffer)
        {
            state.pipeline = pipeline;
            state.indexBuffer = nvrhi::IndexBufferBinding().setBuffer(draw.indexBuffer).setFormat(draw.indexFormat);
            commands.setGraphicsState(state);
        }
        commands.setPushConstants(&draw.constants, sizeof(draw.constants));
        commands.drawIndexed(
            nvrhi::DrawArguments().setVertexCount(draw.indexCount).setStartIndexLocation(draw.firstIndex));
    }
}

} // namespace reality::renderer
