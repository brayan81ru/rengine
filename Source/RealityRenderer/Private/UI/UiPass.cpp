#include "UI/UiPass.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/UiConstants.h"
#include "UI/UiDrawList.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Resources/SamplerCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/UI/UiFilter.h>
#include <ShaderLayouts/Core_UI/Core_2D_Sprites_UI.h>
#include <ShaderLayouts/Core_UI/Core_Fonts_UI.h>

#include <cstdint>
#include <span>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Core_UI::Core_2D_Sprites_UI::UiQuadData::Matches<UiQuadData>());
static_assert(shaderlayout::Core_UI::Core_2D_Sprites_UI::UiConstants::Matches<UiConstants>());
static_assert(shaderlayout::Core_UI::Core_Fonts_UI::UiQuadData::Matches<UiQuadData>());
static_assert(shaderlayout::Core_UI::Core_Fonts_UI::UiConstants::Matches<UiConstants>());

// The constants of Ui.hlsli.
static_assert(static_cast<std::uint32_t>(UiFilter::Linear) == 0);
static_assert(static_cast<std::uint32_t>(UiFilter::Nearest) == 1);
static_assert(static_cast<std::uint32_t>(UiFilter::Count) == 2);

constexpr std::uint32_t kQuadsSlot = 0;
constexpr std::uint32_t kSamplersSlot = 1;
constexpr std::uint32_t kPushConstantsSlot = 2;

constexpr std::uint32_t kInitialQuads = 1024;
constexpr std::uint32_t kVerticesPerQuad = 6;

} // namespace

UiPass::UiPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<UiPass> UiPass::Create(const RendererContext& context, nvrhi::Format outputFormat)
{
    std::unique_ptr<UiPass> pass(new UiPass(context, outputFormat));
    pass->m_quads = DynamicBuffer::Create(context, "UiQuads", sizeof(UiQuadData), kInitialQuads);

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kQuadsSlot))
        .addItem(nvrhi::BindingLayoutItem::Sampler(kSamplersSlot).setSize(static_cast<std::uint32_t>(UiFilter::Count)))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(UiConstants)));
    pass->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!pass->m_quads || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::One)
        .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
        .setSrcBlendAlpha(nvrhi::BlendFactor::One)
        .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    const auto create = [&](UiQuadKind kind, const char* shader) {
        request.vertexShader = {shader, "mainVS", nvrhi::ShaderType::Vertex, {}};
        request.pixelShader = rendercore::ShaderKey{shader, "mainPS", nvrhi::ShaderType::Pixel, {}};
        const rendercore::GraphicsPipelineId pipeline = context.pipelines.RequestNow(request);
        pass->m_pipelines[static_cast<std::size_t>(kind)] = pipeline;
        return context.pipelines.GetStatus(pipeline) == rendercore::PipelineStatus::Ready;
    };
    const bool hasSprites = create(UiQuadKind::Sprite, "Core_UI/Core_2D_Sprites_UI");
    const bool hasText = create(UiQuadKind::Text, "Core_UI/Core_Fonts_UI");
    if (!hasSprites || !hasText)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the UI could not be created");
        return nullptr;
    }
    return pass;
}

void UiPass::AddPass(rendercore::RenderGraph& graph, const UiDrawList& draws, rendercore::RdgTextureId output)
{
    const rendercore::RdgBufferId quads = m_quads->AddUploadPass(graph, std::as_bytes(draws.GetQuads()));
    if (quads == rendercore::RdgBufferId::Invalid)
    {
        return;
    }
    if (!m_set || m_setBuffer != m_quads->Get())
    {
        nvrhi::BindingSetDesc desc;
        desc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kQuadsSlot, m_quads->Get()))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(UiConstants)));
        for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(UiFilter::Count); ++i)
        {
            nvrhi::SamplerDesc sampler;
            sampler.setAllFilters(static_cast<UiFilter>(i) == UiFilter::Linear);
            sampler.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
            desc.addItem(
                nvrhi::BindingSetItem::Sampler(kSamplersSlot, m_context.samplers.Get(sampler)).setArrayElement(i));
        }
        m_set = GpuFactory::CreateSet(m_context.device, desc, *m_layout);
        m_setBuffer = m_quads->Get();
        if (!m_set)
        {
            return;
        }
    }

    const rendercore::RdgTextureDesc& target = graph.GetResources()[ToIndex(output)].texture;
    UiConstants constants;
    constants.inverseOutputExtent =
        glm::vec2(1.0f / static_cast<float>(target.width), 1.0f / static_cast<float>(target.height));
    constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

    rendercore::RdgPassBuilder pass = graph.AddPass("UI", rendercore::RdgPassKind::Raster);
    pass.Read(quads, rendercore::RdgAccess::ShaderRead);
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Keep});
    pass.Execute([this, &draws, constants](const rendercore::RdgPassContext& context) {
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::ICommandList& commands = context.GetCommandList();
        nvrhi::GraphicsState state;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_set);
        for (const UiBatch& batch : draws.GetBatches())
        {
            state.pipeline = m_context.pipelines.Get(m_pipelines[static_cast<std::size_t>(batch.kind)]);
            if (state.pipeline == nullptr)
            {
                continue;
            }
            commands.setGraphicsState(state);
            UiConstants batchConstants = constants;
            batchConstants.firstQuad = batch.firstQuad;
            commands.setPushConstants(&batchConstants, sizeof(batchConstants));
            commands.draw(
                nvrhi::DrawArguments().setVertexCount(kVerticesPerQuad).setInstanceCount(batch.quadCount));
        }
    });
}

} // namespace reality::renderer
