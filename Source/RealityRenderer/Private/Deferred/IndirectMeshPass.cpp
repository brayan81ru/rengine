#include "Deferred/IndirectMeshPass.h"

#include "Deferred/SceneDrawLists.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ClusterWorkItem.h"
#include "ShaderTypes/DrawListConstants.h"
#include "ShaderTypes/VisibleDraw.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceFeature.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassBuilder.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
#include <cstddef>
#include <span>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::ClusterWorkItem::Matches<ClusterWorkItem>());
static_assert(shaderlayout::GBuffer::Mesh::DrawListConstants::Matches<DrawListConstants>());

// The least that Vulkan guarantees for maxDrawIndirectCount with multiDrawIndirect.
constexpr std::uint32_t kMaxDrawCount = 65535;

rendercore::ShaderKey GetShader(const char* entry, nvrhi::ShaderType stage)
{
    return {"GBuffer/Mesh", entry, stage, {}};
}

// The culling and the front faces of a variant.
void SetRasterState(const MeshPipelineVariant& variant, nvrhi::RenderState& state) noexcept
{
    state.rasterState.cullMode = variant.isTwoSided ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back;
    state.rasterState.frontCounterClockwise = !variant.isMirrored;
}

// nullptr also if the id is Invalid.
template <class Id>
auto* GetPipeline(const RendererContext& context, Id id)
{
    return id != Id::Invalid ? context.pipelines.Get(id) : nullptr;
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
    // AllGraphics does not reach the mesh shader.
    desc.visibility = isForClusters && context.device.GetCaps().Has(rhi::DeviceFeature::MeshShader)
        ? nvrhi::ShaderType::All
        : nvrhi::ShaderType::AllGraphics;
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
                                       const nvrhi::BindingLayoutHandle& clusterLayout, const MeshPipelineDesc& desc,
                                       MeshPipelineSet& pipelines)
{
    rendercore::GraphicsPipelineRequest request;
    request.vertexShader = GetShader("mainVS", nvrhi::ShaderType::Vertex);
    request.pixelShader = desc.pixelShader;
    request.renderState = desc.renderState;
    SetRasterState(desc.variant, request.renderState);
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(bindings.GetLayout());
    request.bindingLayouts.push_back(instanceLayout);
    request.framebufferInfo = desc.framebufferInfo;

    const std::uint32_t variant = desc.variant.ToIndex();
    const rendercore::GraphicsPipelineId instances = context.pipelines.RequestNow(request);
    pipelines.instances[variant] = instances;
    bool isReady = context.pipelines.GetStatus(instances) == rendercore::PipelineStatus::Ready;

    // The same for the clusters, with the faces that cullMode leaves.
    request.vertexShader = GetShader("clusterVS", nvrhi::ShaderType::Vertex);
    request.bindingLayouts.back() = clusterLayout;
    const auto createClusterPipelines = [&](nvrhi::RasterCullMode cullMode, rendercore::GraphicsPipelineId& indices,
                                            rendercore::MeshletPipelineId& meshes) {
        request.renderState.rasterState.cullMode = cullMode;
        indices = context.pipelines.RequestNow(request);
        isReady = context.pipelines.GetStatus(indices) == rendercore::PipelineStatus::Ready && isReady;
        if (!context.device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
        {
            return;
        }
        rendercore::MeshletPipelineRequest meshlets;
        meshlets.meshShader = GetShader("clusterMS", nvrhi::ShaderType::Mesh);
        meshlets.pixelShader = request.pixelShader;
        meshlets.renderState = request.renderState;
        meshlets.bindingLayouts = request.bindingLayouts;
        meshlets.framebufferInfo = request.framebufferInfo;
        meshes = context.pipelines.RequestNow(meshlets);
        isReady = context.pipelines.GetStatus(meshes) == rendercore::PipelineStatus::Ready && isReady;
    };
    const bool isInTwoParts = desc.variant.isTwoSided && !desc.framebufferInfo.colorFormats.empty();
    createClusterPipelines(isInTwoParts ? nvrhi::RasterCullMode::Back : request.renderState.rasterState.cullMode,
                           pipelines.clusterIndices[variant], pipelines.clusterMeshes[variant]);
    if (isInTwoParts)
    {
        createClusterPipelines(nvrhi::RasterCullMode::Front, pipelines.clusterBackIndices[variant],
                               pipelines.clusterBackMeshes[variant]);
    }
    if (!isReady)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the meshes for the variant {} could not be created",
                    variant);
        return false;
    }
    return true;
}

void IndirectMeshPass::DeclareReads(rendercore::RdgPassBuilder& pass, const SceneBufferIds& sceneBuffers,
                                    const SceneDrawLists& lists)
{
    using rendercore::RdgAccess;
    if (lists.HasInstances() || lists.HasClusters())
    {
        sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
    }
    if (lists.HasInstances())
    {
        pass.Read(lists.instances.commands, RdgAccess::IndirectRead);
        pass.Read(lists.instances.visibleDraws, RdgAccess::NonPixelShaderRead);
    }
    if (lists.HasClusters())
    {
        pass.Read(lists.clusters.arguments, RdgAccess::IndirectRead);
        pass.Read(lists.clusters.clusters, RdgAccess::NonPixelShaderRead);
        pass.Read(lists.clusters.buckets, RdgAccess::NonPixelShaderRead);
        if (lists.clusters.backend == ClusterBackend::IndexBuffer)
        {
            pass.Read(lists.clusters.indices, RdgAccess::IndexRead);
        }
    }
}

void IndirectMeshPass::Draw(const rendercore::RdgPassContext& pass, const RendererContext& context,
                            const SceneBindings& bindings, const nvrhi::BindingLayoutHandle& instanceLayout,
                            const nvrhi::BindingLayoutHandle& clusterLayout, const MeshPipelineSet& pipelines,
                            const GpuScene& scene, const MeshTables& meshes, const SceneDrawLists& lists)
{
    if (bindings.Get() == nullptr)
    {
        return;
    }
    if (lists.HasInstances())
    {
        DrawInstances(pass, context, bindings, instanceLayout, pipelines, scene, meshes, lists.instances);
    }
    if (lists.HasClusters())
    {
        DrawClusters(pass, context, bindings, clusterLayout, pipelines, lists.clusters);
    }
}

void IndirectMeshPass::DrawInstances(const rendercore::RdgPassContext& pass, const RendererContext& context,
                                     const SceneBindings& bindings, const nvrhi::BindingLayoutHandle& layout,
                                     const MeshPipelineSet& pipelines, const GpuScene& scene, const MeshTables& meshes,
                                     const InstanceDrawLists& lists)
{
    nvrhi::IBuffer& commandBuffer = pass.GetBuffer(lists.commands);
    nvrhi::IBuffer& visibleDraws = pass.GetBuffer(lists.visibleDraws);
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
    nvrhi::IBindingSet* const set = context.bindingSets.Get(setDesc, *layout);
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

void IndirectMeshPass::DrawClusters(const rendercore::RdgPassContext& pass, const RendererContext& context,
                                    const SceneBindings& bindings, const nvrhi::BindingLayoutHandle& layout,
                                    const MeshPipelineSet& pipelines, const ClusterDrawLists& lists)
{
    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kVisibleClustersSlot, &pass.GetBuffer(lists.clusters)))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kBucketsSlot, &pass.GetBuffer(lists.buckets)))
        .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(DrawListConstants)));
    nvrhi::IBindingSet* const set = context.bindingSets.Get(setDesc, *layout);
    if (set == nullptr)
    {
        return;
    }

    nvrhi::ICommandList& commands = pass.GetCommandList();
    nvrhi::IFramebuffer& framebuffer = pass.GetFramebuffer();
    nvrhi::IBuffer& arguments = pass.GetBuffer(lists.arguments);
    // The CPU does not know which variants have clusters: without them, the call draws nothing.
    if (lists.backend == ClusterBackend::MeshShader)
    {
        nvrhi::MeshletState state;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
        context.tables.AddSets(state.bindings);
        state.bindings.push_back(bindings.Get());
        state.bindings.push_back(set);
        state.indirectParams = &arguments;
        for (std::uint32_t variant = 0; variant < MeshPipelineVariant::kCount; ++variant)
        {
            // The back faces first, if they go apart.
            for (const auto* const ids : {&pipelines.clusterBackMeshes, &pipelines.clusterMeshes})
            {
                state.pipeline = GetPipeline(context, (*ids)[variant]);
                if (state.pipeline == nullptr)
                {
                    continue;
                }
                commands.setMeshletState(state);
                const DrawListConstants constants{variant};
                commands.setPushConstants(&constants, sizeof(constants));
                commands.dispatchMeshIndirect(
                    variant * static_cast<std::uint32_t>(sizeof(nvrhi::DispatchIndirectArguments)), 1);
            }
        }
        return;
    }

    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(framebuffer.getFramebufferInfo().getViewport());
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(bindings.Get());
    state.bindings.push_back(set);
    state.indexBuffer =
        nvrhi::IndexBufferBinding().setBuffer(&pass.GetBuffer(lists.indices)).setFormat(nvrhi::Format::R32_UINT);
    state.indirectParams = &arguments;
    for (std::uint32_t variant = 0; variant < MeshPipelineVariant::kCount; ++variant)
    {
        for (const auto* const ids : {&pipelines.clusterBackIndices, &pipelines.clusterIndices})
        {
            state.pipeline = GetPipeline(context, (*ids)[variant]);
            if (state.pipeline == nullptr)
            {
                continue;
            }
            commands.setGraphicsState(state);
            const DrawListConstants constants{variant};
            commands.setPushConstants(&constants, sizeof(constants));
            commands.drawIndexedIndirect(
                variant * static_cast<std::uint32_t>(sizeof(nvrhi::DrawIndexedIndirectArguments)), 1);
        }
    }
}

} // namespace reality::renderer
