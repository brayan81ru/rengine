#include "Deferred/MeshPass.h"

#include "Deferred/MeshBindings.h"
#include "Deferred/MeshDraw.h"
#include "RendererContext.h"

#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <nvrhi/nvrhi.h>

namespace reality::renderer
{
namespace
{

rendercore::ShaderKey GetShader(const char* entry, nvrhi::ShaderType stage)
{
    return {"GBuffer/Mesh", entry, stage, {}};
}

} // namespace

rendercore::GraphicsPipelineRequest MeshPass::MakeRequest(const RendererContext& context, const MeshBindings& bindings,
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

rendercore::GraphicsPipelineRequest MeshPass::MakeDepthRequest(const RendererContext& context,
                                                               const MeshBindings& bindings,
                                                               const MeshPipelineVariant& variant)
{
    rendercore::GraphicsPipelineRequest request = MakeRequest(context, bindings, variant);
    if (variant.isMasked)
    {
        request.pixelShader = GetShader("maskedPS", nvrhi::ShaderType::Pixel);
    }
    // Depth is reversed: the nearest is the greatest.
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = true;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
    return request;
}

void MeshPass::Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, const RendererContext& context,
                    const MeshBindings& bindings, const Pipelines& pipelines, std::span<const MeshDraw> draws)
{
    if (draws.empty() || bindings.Get() == nullptr)
    {
        return;
    }
    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(bindings.Get());

    for (const MeshDraw& draw : draws)
    {
        nvrhi::IGraphicsPipeline* const pipeline = context.pipelines.Get(pipelines[draw.variant.ToIndex()]);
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
