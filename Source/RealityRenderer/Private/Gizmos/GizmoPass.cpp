#include "Gizmos/GizmoPass.h"

#include "Gizmos/GizmoDrawList.h"
#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/DebugDraw/DebugDepthMode.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Gizmos/GizmoLine.h>
#include <ShaderLayouts/Gizmos/GizmoTriangle.h>

#include <algorithm>
#include <cstdint>
#include <span>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Gizmos::GizmoLine::GizmoLineData::Matches<GizmoLineData>());
static_assert(shaderlayout::Gizmos::GizmoLine::GizmoConstants::Matches<GizmoConstants>());
static_assert(shaderlayout::Gizmos::GizmoLine::ViewConstants::Matches<ViewConstants>());
static_assert(shaderlayout::Gizmos::GizmoTriangle::GizmoTriangleData::Matches<GizmoTriangleData>());
static_assert(shaderlayout::Gizmos::GizmoTriangle::GizmoConstants::Matches<GizmoConstants>());
static_assert(shaderlayout::Gizmos::GizmoTriangle::ViewConstants::Matches<ViewConstants>());

// The constants of Gizmo.hlsli.
static_assert(static_cast<std::uint32_t>(core::DebugDepthMode::Tested) == 0);
static_assert(static_cast<std::uint32_t>(core::DebugDepthMode::Dimmed) == 1);
static_assert(static_cast<std::uint32_t>(core::DebugDepthMode::Always) == 2);

core::CVar<bool> CVarEnabled("r.DebugDraw.Enabled", true, "Draws the debug lines and triangles.");
core::CVar<float> CVarOccludedOpacity("r.DebugDraw.OccludedOpacity", 0.25f,
                                      "Opacity of what is dimmed where the scene hides it, from 0 to 1.");
core::CVar<float> CVarDepthBias("r.DebugDraw.DepthBias", 0.002f,
                                "Fraction of the distance that something must be in front to hide a debug primitive, "
                                "from 0 to 0.1.");

constexpr std::uint32_t kViewSlot = 0;
constexpr std::uint32_t kElementsSlot = 1;
constexpr std::uint32_t kDepthSlot = 2;
constexpr std::uint32_t kPushConstantsSlot = 3;

constexpr std::uint32_t kInitialLines = 1024;
constexpr std::uint32_t kInitialTriangles = 256;

constexpr std::uint32_t kVerticesPerLine = 6;
constexpr std::uint32_t kVerticesPerTriangle = 3;

} // namespace

GizmoPass::GizmoPass(const RendererContext& context, nvrhi::IBuffer& view, nvrhi::Format outputFormat) noexcept
    : m_context(context)
    , m_viewBuffer(&view)
    , m_outputFormat(outputFormat)
{
}

std::unique_ptr<GizmoPass> GizmoPass::Create(const RendererContext& context, nvrhi::IBuffer& view,
                                             nvrhi::Format outputFormat, bool isRequired)
{
    std::unique_ptr<GizmoPass> pass(new GizmoPass(context, view, outputFormat));
    pass->m_lines = DynamicBuffer::Create(context, "GizmoLines", sizeof(GizmoLineData), kInitialLines);
    pass->m_triangles = DynamicBuffer::Create(context, "GizmoTriangles", sizeof(GizmoTriangleData), kInitialTriangles);

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kViewSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kElementsSlot))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(kDepthSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(GizmoConstants)));
    pass->m_layout = BindingLayoutCache::GetOrCreate(context, desc);
    if (!pass->m_lines || !pass->m_triangles || !pass->m_layout)
    {
        return nullptr;
    }

    rendercore::GraphicsPipelineRequest request;
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.renderState.depthStencilState.depthWriteEnable = false;
    request.renderState.blendState.targets[0]
        .setBlendEnable(true)
        .setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
        .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
        .setSrcBlendAlpha(nvrhi::BlendFactor::One)
        .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
    request.bindingLayouts.push_back(pass->m_layout);
    request.framebufferInfo.addColorFormat(outputFormat);
    const auto create = [&](const char* shader, OnDemandGraphicsPipeline& pipeline) {
        request.vertexShader = {shader, "mainVS", nvrhi::ShaderType::Vertex, {}};
        request.pixelShader = rendercore::ShaderKey{shader, "mainPS", nvrhi::ShaderType::Pixel, {}};
        pipeline.SetRequest(request);
        if (isRequired)
        {
            pipeline.Prepare(context.pipelines, rendercore::PipelineUrgency::Required);
        }
    };
    create("Gizmos/GizmoLine", pass->m_linePipeline);
    create("Gizmos/GizmoTriangle", pass->m_trianglePipeline);
    return pass;
}

void GizmoPass::AddPass(rendercore::RenderGraph& graph, const GizmoDrawList& draws, rendercore::RdgTextureId sceneDepth,
                        rendercore::RdgTextureId output)
{
    if (!CVarEnabled.Get())
    {
        return;
    }
    const std::span<const GizmoLineData> lines = draws.GetLines();
    const std::span<const GizmoTriangleData> triangles = draws.GetTriangles();
    // Those that are used and are not ready yet are not drawn.
    const bool areLinesReady = lines.empty() || m_linePipeline.Prepare(m_context.pipelines);
    const bool areTrianglesReady = triangles.empty() || m_trianglePipeline.Prepare(m_context.pipelines);
    if (!areLinesReady || !areTrianglesReady)
    {
        return;
    }
    const rendercore::RdgBufferId lineBuffer = m_lines->AddUploadPass(graph, std::as_bytes(lines));
    const rendercore::RdgBufferId triangleBuffer = m_triangles->AddUploadPass(graph, std::as_bytes(triangles));
    const bool hasLines = lineBuffer != rendercore::RdgBufferId::Invalid;
    const bool hasTriangles = triangleBuffer != rendercore::RdgBufferId::Invalid;
    if (!hasLines && !hasTriangles)
    {
        return;
    }

    const rendercore::RdgTextureDesc& target = graph.GetResources()[ToIndex(output)].texture;
    m_constants.outputExtent = glm::vec2(static_cast<float>(target.width), static_cast<float>(target.height));
    m_constants.occludedOpacity = std::clamp(CVarOccludedOpacity.Get(), 0.0f, 1.0f);
    m_constants.depthBias = std::clamp(CVarDepthBias.Get(), 0.0f, 0.1f);
    m_constants.isOutputSrgb = nvrhi::getFormatInfo(m_outputFormat).isSRGB ? 1u : 0u;

    rendercore::RdgPassBuilder pass = graph.AddPass("DebugDraw", rendercore::RdgPassKind::Raster);
    if (hasLines)
    {
        pass.Read(lineBuffer, rendercore::RdgAccess::NonPixelShaderRead);
    }
    if (hasTriangles)
    {
        pass.Read(triangleBuffer, rendercore::RdgAccess::NonPixelShaderRead);
    }
    pass.Read(sceneDepth, rendercore::RdgAccess::PixelShaderRead);
    pass.Color({.texture = output, .load = rendercore::RdgLoad::Keep});
    const auto lineCount = hasLines ? static_cast<std::uint32_t>(lines.size()) : 0u;
    const auto triangleCount = hasTriangles ? static_cast<std::uint32_t>(triangles.size()) : 0u;
    pass.Execute([this, sceneDepth, lineCount, triangleCount](const rendercore::RdgPassContext& context) {
        nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
        nvrhi::ICommandList& commands = context.GetCommandList();
        const auto draw = [&](const OnDemandGraphicsPipeline& usedPipeline, nvrhi::IBuffer* elements,
                              std::uint32_t vertexCount) {
            if (vertexCount == 0)
            {
                return;
            }
            nvrhi::BindingSetDesc desc;
            desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kViewSlot, m_viewBuffer))
                .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kElementsSlot, elements))
                .addItem(nvrhi::BindingSetItem::Texture_SRV(kDepthSlot, &context.GetTexture(sceneDepth)))
                .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(m_constants)));
            nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layout);
            nvrhi::IGraphicsPipeline* const pipeline = usedPipeline.Get(m_context.pipelines);
            if (set == nullptr || pipeline == nullptr)
            {
                return;
            }
            nvrhi::GraphicsState state;
            state.pipeline = pipeline;
            state.framebuffer = &framebuffer;
            state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
            state.bindings.push_back(set);
            commands.setGraphicsState(state);
            commands.setPushConstants(&m_constants, sizeof(m_constants));
            commands.draw(nvrhi::DrawArguments().setVertexCount(vertexCount));
        };
        draw(m_trianglePipeline, m_triangles->Get(), triangleCount * kVerticesPerTriangle);
        draw(m_linePipeline, m_lines->Get(), lineCount * kVerticesPerLine);
    });
}

} // namespace reality::renderer
