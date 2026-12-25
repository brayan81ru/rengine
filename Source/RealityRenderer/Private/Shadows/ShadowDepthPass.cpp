#include "Shadows/ShadowDepthPass.h"

#include "Deferred/IndirectMeshPass.h"
#include "Deferred/SceneDrawLists.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Material/MaterialProgram.h"
#include "RendererContext.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ViewConstants.h"
#include "Shadows/ShadowDepthTarget.h"
#include "Shadows/ShadowMaps.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <nvrhi/utils.h>

#include <cstddef>
#include <utility>

namespace reality::renderer
{
namespace
{

// The instances and the clusters of each call are two passes, and each one writes the constants.
constexpr std::uint32_t kWritesPerFrame = 2 * ShadowDepthPass::kMaxPassesPerFrame;

ViewConstants MakeViewConstants(const glm::mat4& viewProjection, float resolution)
{
    ViewConstants view;
    view.viewProjection = viewProjection;
    view.inverseViewProjection = glm::mat4(glm::inverse(glm::dmat4(viewProjection)));
    view.extent = glm::vec2(resolution);
    view.inverseExtent = 1.0f / view.extent;
    return view;
}

} // namespace

ShadowDepthPass::ShadowDepthPass(const RendererContext& context) noexcept
    : m_context(context)
{
}

ShadowDepthPass::~ShadowDepthPass() = default;

std::unique_ptr<ShadowDepthPass> ShadowDepthPass::Create(const RendererContext& context)
{
    std::unique_ptr<ShadowDepthPass> pass(new ShadowDepthPass(context));
    pass->m_viewBuffer = GpuFactory::CreateBuffer(
        context.device, nvrhi::utils::CreateVolatileConstantBufferDesc(
                            static_cast<std::uint32_t>(sizeof(ViewConstants)), "Shadow view",
                            (rhi::FramesInFlight::kMaxCount + 1) * kWritesPerFrame));
    pass->m_bindings = SceneBindings::Create(context);
    pass->m_pipelines.instanceLayout = IndirectMeshPass::CreateLayout(context, false);
    pass->m_pipelines.clusterLayout = IndirectMeshPass::CreateLayout(context, true);
    const bool isReady = pass->m_viewBuffer && pass->m_bindings && pass->m_pipelines.instanceLayout
        && pass->m_pipelines.clusterLayout;
    if (!isReady)
    {
        return nullptr;
    }
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = {"Shadows/ShadowMask", "mainVS", nvrhi::ShaderType::Vertex, {}};
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = true;
    request.renderState.depthStencilState.depthWriteEnable = true;
    request.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Always;
    request.framebufferInfo.setDepthFormat(ShadowMaps::kFormat);
    pass->m_clearPipeline = context.pipelines.Request(request, rendercore::PipelineUrgency::Required);
    return pass;
}

void ShadowDepthPass::AddProgram(MaterialProgramId id, const MaterialProgram& program, rendercore::PipelineUrgency urgency)
{
    REALITY_ASSERT(static_cast<std::size_t>(id) == m_pipelines.programs.size());
    MeshPipelineSet& pipelines = m_pipelines.programs.emplace_back();
    for (std::uint32_t i = 0; i < MeshPipelineVariant::kCount; ++i)
    {
        // The two-sided and the mirrored ones are the same pipeline as the others: PipelineLibrary creates it once.
        MeshPipelineDesc desc = IndirectMeshPass::MakeDepthDesc(MeshPipelineVariant::FromIndex(i), program);
        desc.framebufferInfo.setDepthFormat(ShadowMaps::kFormat);
        desc.isDrawingBothFaces = true;
        IndirectMeshPass::RequestPipelines(m_context, *m_bindings, m_pipelines, desc, urgency, pipelines);
    }
}

rendercore::PipelineStatus ShadowDepthPass::GetProgramStatus(MaterialProgramId id) const
{
    return IndirectMeshPass::GetStatus(m_context, m_pipelines.programs[static_cast<std::size_t>(id)]);
}

rendercore::PipelineStatus ShadowDepthPass::GetMeshletStatus(MaterialProgramId id) const
{
    return IndirectMeshPass::GetMeshletStatus(m_context, m_pipelines.programs[static_cast<std::size_t>(id)]);
}

void ShadowDepthPass::RaiseProgram(MaterialProgramId id, rendercore::PipelineUrgency urgency)
{
    IndirectMeshPass::RaisePipelines(m_context, m_pipelines.programs[static_cast<std::size_t>(id)], urgency);
}

bool ShadowDepthPass::Update(const GpuScene& scene, const MeshTables& meshes, nvrhi::IBuffer& materials)
{
    return m_bindings->Update(*m_viewBuffer, scene, meshes, materials);
}

void ShadowDepthPass::ClearRect(const rendercore::RdgPassContext& context, const TexelRect& rect) const
{
    nvrhi::IGraphicsPipeline* const pipeline = m_context.pipelines.Get(m_clearPipeline);
    if (pipeline == nullptr)
    {
        return;
    }
    nvrhi::GraphicsState state;
    state.pipeline = pipeline;
    state.framebuffer = &context.GetFramebuffer();
    state.viewport.addViewportAndScissorRect(IndirectMeshPass::GetViewport(context.GetFramebuffer(), rect));
    nvrhi::ICommandList& commands = context.GetCommandList();
    commands.setGraphicsState(state);
    commands.draw(nvrhi::DrawArguments().setVertexCount(3));
}

void ShadowDepthPass::AddPasses(rendercore::RenderGraph& graph, const ShadowDepthTarget& target,
                                const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                                const SceneBufferIds& sceneBuffers, const SceneDrawLists& lists)
{
    using rendercore::RdgLoad;
    const std::uint32_t index = m_nextPass;
    m_nextPass = (m_nextPass + 1) % kMaxPassesPerFrame;
    m_viewProjections[index] = target.viewProjection;

    const auto addPass = [&](const char* name, const SceneDrawLists& part, RdgLoad load, rendercore::RdgPassFlags flags) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, rendercore::RdgPassKind::Raster);
        pass.Flags(flags);
        IndirectMeshPass::DeclareReads(pass, sceneBuffers, part);
        // A clear of the graph is of the whole slice.
        const bool isClearingRect = load == RdgLoad::Clear && !target.rect.IsEmpty();
        pass.Depth({.texture = target.texture, .load = isClearingRect ? RdgLoad::Keep : load, .clearDepth = 0.0f, .firstSlice = target.slice});
        pass.Execute([this, &programs, &scene, &meshes, part, index, isClearingRect,
                      rect = target.rect](const rendercore::RdgPassContext& context) {
            const nvrhi::IFramebuffer& framebuffer = context.GetFramebuffer();
            const float resolution = static_cast<float>(
                rect.IsEmpty() ? framebuffer.getFramebufferInfo().width : rect.right - rect.left);
            if (isClearingRect)
            {
                ClearRect(context, rect);
            }
            const ViewConstants view = MakeViewConstants(m_viewProjections[index], resolution);
            context.GetCommandList().writeBuffer(m_viewBuffer, &view, sizeof(view));
            IndirectMeshPass::Draw(context, m_context, *m_bindings, m_pipelines, programs, scene, meshes, part, rect);
        });
    };
    if (target.load != RdgLoad::Keep || lists.HasInstances())
    {
        addPass("ShadowDepth", lists.GetInstances(), target.load, rendercore::RdgPassFlags::None);
    }
    if (lists.HasClusters())
    {
        addPass("ShadowDepth.Clusters", lists.GetClusters(), RdgLoad::Keep, lists.GetClusterPassFlags());
    }
}

} // namespace reality::renderer
