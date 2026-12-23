#include "ForwardPlus/ForwardPass.h"

#include "Deferred/GBuffer.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Lighting/LightingInputs.h"
#include "Lighting/LightingPass.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/LightGridConstants.h"
#include "ShaderTypes/PunctualLightData.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/ForwardPlus/Translucent.h>

namespace reality::renderer
{
namespace
{

namespace layout = shaderlayout::ForwardPlus::Translucent;
static_assert(layout::EnvironmentConstants::Matches<EnvironmentConstants>());
static_assert(layout::LightGridConstants::Matches<LightGridConstants>());
static_assert(layout::LightingConstants::Matches<LightingConstants>());
static_assert(layout::PunctualLightData::Matches<PunctualLightData>());
static_assert(layout::ViewConstants::Matches<ViewConstants>());
static_assert(layout::VisibleDraw::Matches<VisibleDraw>());

// The bindings of Shaders/ForwardPlus/Translucent.hlsl in the set of the pass.
constexpr std::uint32_t kLightingSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kPushConstantsSlot = kLightingSlot + LightingBindings::kSlotCount;

constexpr std::size_t GetPipelineIndex(bool isDrawingBackFaces, bool isMirrored) noexcept
{
    return (isDrawingBackFaces ? 2u : 0u) + (isMirrored ? 1u : 0u);
}

} // namespace

ForwardPass::ForwardPass(const RendererContext& context, const SceneBindings& bindings) noexcept
    : m_context(context)
    , m_bindings(bindings)
{
}

std::unique_ptr<ForwardPass> ForwardPass::Create(const RendererContext& context, const SceneBindings& bindings)
{
    std::unique_ptr<ForwardPass> pass(new ForwardPass(context, bindings));
    pass->m_resources = LightingBindings::CreateResources(context);
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    LightingBindings::AddLayoutItems(desc, kLightingSlot);
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(VisibleDraw)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_resources.IsValid() || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"ForwardPlus/Translucent", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{"ForwardPlus/Translucent", "mainPS", nvrhi::ShaderType::Pixel, {}};
    // Depth is reversed: the nearest is the greatest.
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::GreaterOrEqual;
    request.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::One)
        .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
        .setSrcBlendAlpha(nvrhi::BlendFactor::One)
        .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(bindings.GetLayout());
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(GBuffer::kSceneColorFormat).setDepthFormat(GBuffer::kDepthFormat);
    for (const bool isDrawingBackFaces : {false, true})
    {
        for (const bool isMirrored : {false, true})
        {
            request.renderState.rasterState.cullMode =
                isDrawingBackFaces ? nvrhi::RasterCullMode::Front : nvrhi::RasterCullMode::Back;
            request.renderState.rasterState.frontCounterClockwise = !isMirrored;
            const rendercore::GraphicsPipelineId pipeline = context.pipelines.RequestNow(request);
            pass->m_pipelines[GetPipelineIndex(isDrawingBackFaces, isMirrored)] = pipeline;
            if (context.pipelines.GetStatus(pipeline) != rendercore::PipelineStatus::Ready)
            {
                REALITY_LOG(LogRenderer, Error, "A pipeline of the translucent surfaces could not be created");
                return nullptr;
            }
        }
    }
    return pass;
}

void ForwardPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MeshTables& meshes,
                          const SceneBufferIds& sceneBuffers, const LightingInputs& inputs,
                          std::span<const TranslucentDraw> draws)
{
    if (draws.empty() || !inputs.lightGrid.IsValid())
    {
        return;
    }
    m_lighting = LightingPass::MakeConstants(inputs.directionalLights, inputs.exposure);
    m_environment = inputs.environment;

    rendercore::RdgPassBuilder pass = graph.AddPass("Translucents", rendercore::RdgPassKind::Raster);
    sceneBuffers.DeclareReads(pass, rendercore::RdgAccess::ShaderRead);
    const LightingBindings::Inputs lighting = LightingBindings::DeclareReads(pass, inputs);
    pass.Color({.texture = gbuffer.sceneColor, .load = rendercore::RdgLoad::Keep});
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this, &meshes, lighting, draws](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc desc;
        LightingBindings::AddSetItems(desc, kLightingSlot, context, m_resources, lighting);
        desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(VisibleDraw)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
        if (set == nullptr || m_bindings.Get() == nullptr)
        {
            return;
        }

        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_resources.lighting, &m_lighting, sizeof(m_lighting));
        commands.writeBuffer(m_resources.environment, &m_environment, sizeof(m_environment));
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::GraphicsState state;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_bindings.Get());
        state.bindings.push_back(set);
        state.indexBuffer =
            nvrhi::IndexBufferBinding().setBuffer(meshes.GetIndexBuffer()).setFormat(nvrhi::Format::R32_UINT);

        const auto drawFaces = [&](const TranslucentDraw& draw, bool isDrawingBackFaces) {
            nvrhi::IGraphicsPipeline* const pipeline =
                m_context.pipelines.Get(m_pipelines[GetPipelineIndex(isDrawingBackFaces, draw.isMirrored)]);
            if (pipeline == nullptr)
            {
                return;
            }
            if (state.pipeline != pipeline)
            {
                state.pipeline = pipeline;
                commands.setGraphicsState(state);
            }
            commands.setPushConstants(&draw.data, sizeof(draw.data));
            commands.drawIndexed(
                nvrhi::DrawArguments().setVertexCount(draw.indexCount).setStartIndexLocation(draw.firstIndex));
        };
        for (const TranslucentDraw& draw : draws)
        {
            if (draw.isTwoSided)
            {
                drawFaces(draw, true);
            }
            drawFaces(draw, false);
        }
    });
}

} // namespace reality::renderer
