#include "Deferred/IndirectMeshPass.h"

#include "Deferred/SceneDrawLists.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/DrawListConstants.h"
#include "ShaderTypes/VisibleDraw.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassBuilder.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <algorithm>
#include <cstddef>
#include <span>

namespace reality::renderer
{
namespace
{

// The least that Vulkan guarantees for maxDrawIndirectCount with multiDrawIndirect.
constexpr std::uint32_t kMaxDrawCount = 65535;

rendercore::ShaderKey GetShader(const char* entry, nvrhi::ShaderType stage)
{
    return {"GBuffer/Mesh", entry, stage, {}};
}

bool HasInstances(const SceneDrawLists& lists) noexcept
{
    return lists.instances.commands != rendercore::RdgBufferId::Invalid
        && lists.instances.visibleDraws != rendercore::RdgBufferId::Invalid;
}

// Nothing checks what an indirect command reads on the GPU: a wrong one may lose the device. All of it is known here
// except instanceCount, which the culling limits to the range of each command.
bool AreCommandsValid(const DrawBatches& batches, const nvrhi::IBuffer& commands, const nvrhi::IBuffer& visibleDraws,
                      const nvrhi::IBuffer& indices)
{
    const std::span<const nvrhi::DrawIndexedIndirectArguments> all = batches.GetCommands();
    const std::uint64_t indexCount = indices.getDesc().byteSize / sizeof(std::uint32_t);
    const std::uint64_t visibleCount = visibleDraws.getDesc().byteSize / sizeof(VisibleDraw);
    return all.size_bytes() <= commands.getDesc().byteSize && batches.GetVisibleCapacity() <= visibleCount
        && std::ranges::all_of(all, [&](const nvrhi::DrawIndexedIndirectArguments& command) {
               return std::uint64_t{command.startIndexLocation} + command.indexCount <= indexCount
                   && command.baseVertexLocation == 0 && command.startInstanceLocation < visibleCount;
           });
}

} // namespace

nvrhi::BindingLayoutHandle IndirectMeshPass::CreateLayout(const RendererContext& context, bool isForClusters)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::AllGraphics;
    if (isForClusters)
    {
        desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kVisibleClustersSlot))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kBucketsSlot));
    }
    else
    {
        desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(kVisibleDrawsSlot));
    }
    desc.addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(DrawListConstants)));
    return GpuFactory::CreateLayout(context.device, desc);
}

MeshPipelineDesc IndirectMeshPass::MakeDepthDesc(const MeshPipelineVariant& variant)
{
    MeshPipelineDesc desc;
    desc.variant = variant;
    if (variant.isMasked)
    {
        desc.pixelShader = GetShader("maskedPS", nvrhi::ShaderType::Pixel);
    }
    // Depth is reversed: the nearest is the greatest.
    desc.renderState.depthStencilState.depthTestEnable = true;
    desc.renderState.depthStencilState.depthWriteEnable = true;
    desc.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
    return desc;
}

bool IndirectMeshPass::CreatePipelines(const RendererContext& context, const SceneBindings& bindings,
                                       const nvrhi::BindingLayoutHandle& instanceLayout,
                                       const nvrhi::BindingLayoutHandle& /*clusterLayout: Ticket 7.5*/,
                                       const MeshPipelineDesc& desc, MeshPipelineSet& pipelines)
{
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = GetShader("mainVS", nvrhi::ShaderType::Vertex);
    request.pixelShader = desc.pixelShader;
    request.renderState = desc.renderState;
    nvrhi::RasterState& raster = request.renderState.rasterState;
    raster.cullMode = desc.variant.isTwoSided ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back;
    raster.frontCounterClockwise = !desc.variant.isMirrored;
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(bindings.GetLayout());
    request.bindingLayouts.push_back(instanceLayout);
    request.framebufferInfo = desc.framebufferInfo;

    const rendercore::GraphicsPipelineId id = context.pipelines.RequestNow(request);
    pipelines.instances[desc.variant.ToIndex()] = id;
    if (context.pipelines.GetStatus(id) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the meshes for the variant {} could not be created",
                    desc.variant.ToIndex());
        return false;
    }
    return true;
}

void IndirectMeshPass::DeclareReads(rendercore::RdgPassBuilder& pass, const SceneBufferIds& sceneBuffers,
                                    const SceneDrawLists& lists)
{
    REALITY_ASSERT_MSG(lists.clusters.arguments == rendercore::RdgBufferId::Invalid, "Clusters: Ticket 7.5");
    if (!HasInstances(lists))
    {
        return;
    }
    sceneBuffers.DeclareReads(pass, rendercore::RdgAccess::NonPixelShaderRead);
    pass.Read(lists.instances.commands, rendercore::RdgAccess::IndirectRead);
    pass.Read(lists.instances.visibleDraws, rendercore::RdgAccess::NonPixelShaderRead);
}

void IndirectMeshPass::Draw(const rendercore::RdgPassContext& pass, const RendererContext& context,
                            const SceneBindings& bindings, const nvrhi::BindingLayoutHandle& instanceLayout,
                            const nvrhi::BindingLayoutHandle& /*clusterLayout: Ticket 7.5*/,
                            const MeshPipelineSet& pipelines, const GpuScene& scene, const MeshTables& meshes,
                            const SceneDrawLists& lists)
{
    if (!HasInstances(lists) || bindings.Get() == nullptr)
    {
        return;
    }
    nvrhi::IBuffer& commandBuffer = pass.GetBuffer(lists.instances.commands);
    nvrhi::IBuffer& visibleDraws = pass.GetBuffer(lists.instances.visibleDraws);
    const DrawBatches& batches = scene.GetBatches();
    if (!AreCommandsValid(batches, commandBuffer, visibleDraws, *meshes.GetIndexBuffer()))
    {
        REALITY_ASSERT_MSG(false, "A draw command is out of its buffers");
        REALITY_LOG(LogRenderer, Error, "A draw command is out of its buffers: the meshes are not drawn");
        return;
    }

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kVisibleDrawsSlot, &visibleDraws))
        .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(DrawListConstants)));
    nvrhi::IBindingSet* const set = context.bindingSets.Get(setDesc, *instanceLayout);
    if (set == nullptr)
    {
        return;
    }

    nvrhi::ICommandList& commands = pass.GetCommandList();
    nvrhi::IFramebuffer& framebuffer = pass.GetFramebuffer();
    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(bindings.Get());
    state.bindings.push_back(set);
    state.indexBuffer =
        nvrhi::IndexBufferBinding().setBuffer(meshes.GetIndexBuffer()).setFormat(nvrhi::Format::R32_UINT);
    state.indirectParams = &commandBuffer;
    for (std::uint32_t variant = 0; variant < MeshPipelineVariant::kCount; ++variant)
    {
        const DrawBatches::Range& range = batches.GetVariantRanges()[variant];
        nvrhi::IGraphicsPipeline* const pipeline = context.pipelines.Get(pipelines.instances[variant]);
        if (range.count == 0 || pipeline == nullptr)
        {
            continue;
        }
        state.pipeline = pipeline;
        commands.setGraphicsState(state);
        const DrawListConstants constants{variant};
        commands.setPushConstants(&constants, sizeof(constants));
        for (std::uint32_t drawn = 0; drawn < range.count; drawn += kMaxDrawCount)
        {
            const std::size_t offset =
                std::size_t{range.first + drawn} * sizeof(nvrhi::DrawIndexedIndirectArguments);
            commands.drawIndexedIndirect(static_cast<std::uint32_t>(offset),
                                         std::min(range.count - drawn, kMaxDrawCount));
        }
    }
}

} // namespace reality::renderer
