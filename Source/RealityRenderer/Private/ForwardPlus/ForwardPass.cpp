#include "ForwardPlus/ForwardPass.h"

#include "Deferred/GBuffer.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Lighting/LightingInputs.h"
#include "Lighting/LightingPass.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "Material/ProgramStatus.h"
#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/ForwardPlus/Translucent.h>

#include <cstddef>
#include <utility>

namespace reality::renderer
{
namespace
{

// The other structs of the pixel shader are those of LightingPass.
namespace layout = shaderlayout::ForwardPlus::Translucent;
static_assert(layout::ViewConstants::Matches<ViewConstants>());
static_assert(layout::VisibleDraw::Matches<VisibleDraw>());

// The set of the pass: the bindings of the shader base of each material, such as Shaders/Core_PBR/ShaderBase.hlsli, and
// the push constants of Shaders/ForwardPlus/Translucent.hlsl.
constexpr std::uint32_t kLightingSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kFixedShadowMapsSlot = kLightingSlot + LightingBindings::kSlotCount;
constexpr std::uint32_t kComposedShadowMapsSlot = kFixedShadowMapsSlot + 1;
constexpr std::uint32_t kShadowCeilingsSlot = kComposedShadowMapsSlot + 1;
constexpr std::uint32_t kPushConstantsSlot = kShadowCeilingsSlot + 1;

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
    desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(kFixedShadowMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kComposedShadowMapsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kShadowCeilingsSlot));
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(VisibleDraw)));
    pass->m_layout = BindingLayoutCache::GetOrCreate(context, desc);
    return pass->m_resources.IsValid() && pass->m_layout ? std::move(pass) : nullptr;
}

void ForwardPass::AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency)
{
    REALITY_ASSERT(static_cast<std::size_t>(id) == m_pipelines.size());
    Pipelines& pipelines = m_pipelines.emplace_back();
    pipelines.fill(rendercore::GraphicsPipelineId::Invalid);
    if (!program.shaderBase->m_canBlend)
    {
        return;
    }
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {program.shaderBase->m_forwardVertexShader, "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.pixelShader = rendercore::ShaderKey{program.shader, "forwardPS", nvrhi::ShaderType::Pixel, program.options};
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
    m_context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(m_bindings.GetLayout());
    request.bindingLayouts.push_back(m_layout);
    request.framebufferInfo.addColorFormat(GBuffer::kSceneColorFormat).setDepthFormat(GBuffer::kDepthFormat);
    for (const bool isDrawingBackFaces : {false, true})
    {
        for (const bool isMirrored : {false, true})
        {
            request.renderState.rasterState.cullMode =
                isDrawingBackFaces ? nvrhi::RasterCullMode::Front : nvrhi::RasterCullMode::Back;
            request.renderState.rasterState.frontCounterClockwise = !isMirrored;
            pipelines[GetPipelineIndex(isDrawingBackFaces, isMirrored)] = m_context.pipelines.Request(request, urgency);
        }
    }
}

rendercore::PipelineStatus ForwardPass::GetProgramStatus(MaterialProgramId id) const
{
    auto status = rendercore::PipelineStatus::Ready;
    for (const rendercore::GraphicsPipelineId pipeline : m_pipelines[static_cast<std::size_t>(id)])
    {
        if (pipeline != rendercore::GraphicsPipelineId::Invalid)
        {
            status = ProgramStatus::Combine(status, m_context.pipelines.GetStatus(pipeline));
        }
    }
    return status;
}

rendercore::PipelineStatus ForwardPass::GetMeshletStatus(MaterialProgramId) const
{
    return rendercore::PipelineStatus::Ready;
}

void ForwardPass::RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency)
{
    for (const rendercore::GraphicsPipelineId pipeline : m_pipelines[static_cast<std::size_t>(id)])
    {
        if (pipeline != rendercore::GraphicsPipelineId::Invalid)
        {
            m_context.pipelines.Raise(pipeline, urgency);
        }
    }
}

void ForwardPass::AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MaterialPrograms& programs,
                          const MeshTables& meshes, const SceneBufferIds& sceneBuffers, const LightingInputs& inputs,
                          std::span<const TranslucentDraw> draws)
{
    REALITY_ASSERT(draws.empty() || inputs.shadows.IsValid());
    if (draws.empty() || !inputs.lightGrid.IsValid())
    {
        return;
    }
    m_lighting = LightingPass::MakeConstants(inputs.directionalLights, inputs.exposure, inputs.shadowedLight);
    m_environment = inputs.environment;

    rendercore::RdgPassBuilder pass = graph.AddPass("Translucents", rendercore::RdgPassKind::Raster);
    sceneBuffers.DeclareReads(pass, rendercore::RdgAccess::ShaderRead);
    const LightingBindings::Inputs lighting = LightingBindings::DeclareReads(pass, inputs);
    pass.Read(inputs.shadows.fixedMaps, rendercore::RdgAccess::PixelShaderRead);
    pass.Read(inputs.shadows.composedMaps, rendercore::RdgAccess::PixelShaderRead);
    pass.Read(inputs.shadows.ceilings, rendercore::RdgAccess::PixelShaderRead);
    pass.Color({.texture = gbuffer.sceneColor, .load = rendercore::RdgLoad::Keep});
    pass.Depth({.texture = gbuffer.depth, .load = rendercore::RdgLoad::Keep, .isReadOnly = true});
    pass.Execute([this, &programs, &meshes, lighting, fixedMaps = inputs.shadows.fixedMaps,
                  composedMaps = inputs.shadows.composedMaps, ceilings = inputs.shadows.ceilings,
                  draws](const rendercore::RdgPassContext& context) {
        nvrhi::BindingSetDesc desc;
        LightingBindings::AddSetItems(desc, kLightingSlot, context, m_resources, lighting);
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(kFixedShadowMapsSlot, &context.GetTexture(fixedMaps)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kComposedShadowMapsSlot, &context.GetTexture(composedMaps)))
            .addItem(nvrhi::BindingSetItem::Texture_SRV(kShadowCeilingsSlot, &context.GetTexture(ceilings)));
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
            const Pipelines& pipelines = m_pipelines[static_cast<std::size_t>(programs.GetUsable(draw.program))];
            nvrhi::IGraphicsPipeline* const pipeline =
                m_context.pipelines.Get(pipelines[GetPipelineIndex(isDrawingBackFaces, draw.isMirrored)]);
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
            if (programs.IsHidden(draw.program))
            {
                continue;
            }
            if (draw.isTwoSided)
            {
                drawFaces(draw, true);
            }
            drawFaces(draw, false);
        }
    });
}

} // namespace reality::renderer
