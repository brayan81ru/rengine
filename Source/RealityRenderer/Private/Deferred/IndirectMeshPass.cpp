#include "Deferred/IndirectMeshPass.h"

#include "Deferred/SceneDrawLists.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "Material/ProgramStatus.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/BindingLayoutCache.h"
#include "ShaderTypes/ClusterWorkItem.h"
#include "ShaderTypes/DrawListConstants.h"
#include "ShaderTypes/VisibleDraw.h"
#include "Shadows/TexelRect.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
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

// The pipelines of a bucket: the program, or the fallback, and the variant. None if the program is hidden.
struct BucketPipelines
{
    const MeshPipelineSet& set;
    std::uint32_t variant;
};

BucketPipelines GetBucketPipelines(const MeshPassPipelines& pipelines, const MaterialPrograms& programs,
                                   std::uint32_t bucket)
{
    static const MeshPipelineSet kNone; // All of them Invalid.
    const auto program = static_cast<MaterialProgramId>(bucket / MeshPipelineVariant::kCount);
    return {programs.IsHidden(program) ? kNone : pipelines.programs[static_cast<std::size_t>(programs.GetUsable(program))],
            bucket % MeshPipelineVariant::kCount};
}

// The clusters can be drawn without mesh shaders, so nothing waits for them.
constexpr rendercore::PipelineUrgency GetMeshletUrgency(rendercore::PipelineUrgency urgency) noexcept
{
    return std::max(urgency, rendercore::PipelineUrgency::InUse); // From the most to the least urgent.
}

// Calls function with those that are not Invalid.
template <class Ids, class Function>
void ForEach(const Ids& ids, Function&& function)
{
    for (const auto id : ids)
    {
        if (id != Ids::value_type::Invalid)
        {
            function(id);
        }
    }
}

// The culling and the front faces of a variant.
void SetRasterState(const MeshPipelineDesc& desc, nvrhi::RenderState& state) noexcept
{
    const bool isDrawingBothFaces = desc.isDrawingBothFaces || desc.variant.isTwoSided;
    state.rasterState.cullMode = isDrawingBothFaces ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back;
    // Where nothing asks which one is the front, the mirrored ones share the pipeline of the others.
    state.rasterState.frontCounterClockwise = desc.isDrawingBothFaces || !desc.variant.isMirrored;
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
    return BindingLayoutCache::GetOrCreate(context, desc);
}

MeshPipelineDesc IndirectMeshPass::MakeDepthDesc(const MeshPipelineVariant& variant, const MaterialProgram& program)
{
    MeshPipelineDesc desc;
    desc.variant = variant;
    desc.vertexShader = program.shaderBase->m_vertexShader;
    if (variant.isMasked)
    {
        desc.pixelShader = rendercore::ShaderKey{program.shader, "maskedPS", nvrhi::ShaderType::Pixel, program.options};
    }
    // Depth is reversed: the nearest is the greatest.
    desc.renderState.depthStencilState.depthTestEnable = true;
    desc.renderState.depthStencilState.depthWriteEnable = true;
    desc.renderState.depthStencilState.depthFunc = nvrhi::ComparisonFunc::Greater;
    return desc;
}

void IndirectMeshPass::RequestPipelines(const RendererContext& context, const SceneBindings& bindings,
                                        const MeshPassPipelines& layouts, const MeshPipelineDesc& desc,
                                        rendercore::PipelineUrgency urgency, MeshPipelineSet& pipelines)
{
    rendercore::GraphicsPipelineRequest graphics;
    graphics.vertexShader = {desc.vertexShader, "mainVS", nvrhi::ShaderType::Vertex, {}};
    graphics.pixelShader = desc.pixelShader;
    graphics.renderState = desc.renderState;
    SetRasterState(desc, graphics.renderState);
    context.tables.AddLayouts(graphics.bindingLayouts);
    graphics.bindingLayouts.push_back(bindings.GetLayout());
    graphics.bindingLayouts.push_back(layouts.instanceLayout);
    graphics.framebufferInfo = desc.framebufferInfo;

    const std::uint32_t variant = desc.variant.ToIndex();
    pipelines.instances[variant] = context.pipelines.Request(graphics, urgency);

    // The same for the clusters, with the faces that cullMode leaves.
    graphics.vertexShader.entry = "clusterVS";
    graphics.bindingLayouts.back() = layouts.clusterLayout;
    const auto requestClusters = [&](nvrhi::RasterCullMode cullMode, rendercore::GraphicsPipelineId& indices,
                                     rendercore::MeshletPipelineId& meshes) {
        graphics.renderState.rasterState.cullMode = cullMode;
        indices = context.pipelines.Request(graphics, urgency);
        if (!context.device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
        {
            return;
        }
        rendercore::MeshletPipelineRequest meshlets;
        meshlets.meshShader = {desc.vertexShader, "clusterMS", nvrhi::ShaderType::Mesh, {}};
        meshlets.pixelShader = graphics.pixelShader;
        meshlets.renderState = graphics.renderState;
        meshlets.bindingLayouts = graphics.bindingLayouts;
        meshlets.framebufferInfo = graphics.framebufferInfo;
        meshes = context.pipelines.Request(meshlets, GetMeshletUrgency(urgency));
    };
    const bool isInTwoParts = desc.variant.isTwoSided && !desc.framebufferInfo.colorFormats.empty();
    requestClusters(isInTwoParts ? nvrhi::RasterCullMode::Back : graphics.renderState.rasterState.cullMode,
                    pipelines.clusterIndices[variant], pipelines.clusterMeshes[variant]);
    if (isInTwoParts)
    {
        requestClusters(nvrhi::RasterCullMode::Front, pipelines.clusterBackIndices[variant],
                        pipelines.clusterBackMeshes[variant]);
    }
}

void IndirectMeshPass::RaisePipelines(const RendererContext& context, const MeshPipelineSet& pipelines,
                                      rendercore::PipelineUrgency urgency)
{
    const auto raise = [&](auto id) { context.pipelines.Raise(id, urgency); };
    ForEach(pipelines.instances, raise);
    ForEach(pipelines.clusterIndices, raise);
    ForEach(pipelines.clusterBackIndices, raise);
    const auto raiseMeshes = [&](auto id) { context.pipelines.Raise(id, GetMeshletUrgency(urgency)); };
    ForEach(pipelines.clusterMeshes, raiseMeshes);
    ForEach(pipelines.clusterBackMeshes, raiseMeshes);
}

rendercore::PipelineStatus IndirectMeshPass::GetStatus(const RendererContext& context, const MeshPipelineSet& pipelines)
{
    auto status = rendercore::PipelineStatus::Ready;
    const auto add = [&](auto id) { status = ProgramStatus::Combine(status, context.pipelines.GetStatus(id)); };
    ForEach(pipelines.instances, add);
    ForEach(pipelines.clusterIndices, add);
    ForEach(pipelines.clusterBackIndices, add);
    return status;
}

rendercore::PipelineStatus IndirectMeshPass::GetMeshletStatus(const RendererContext& context,
                                                              const MeshPipelineSet& pipelines)
{
    auto status = rendercore::PipelineStatus::Ready;
    const auto add = [&](auto id) { status = ProgramStatus::Combine(status, context.pipelines.GetStatus(id)); };
    ForEach(pipelines.clusterMeshes, add);
    ForEach(pipelines.clusterBackMeshes, add);
    return status;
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
                            const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                            const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                            const SceneDrawLists& lists)
{
    Draw(pass, context, bindings, pipelines, programs, scene, meshes, lists, TexelRect{});
}

nvrhi::Viewport IndirectMeshPass::GetViewport(const nvrhi::IFramebuffer& framebuffer, const TexelRect& rect)
{
    if (rect.IsEmpty())
    {
        return framebuffer.getFramebufferInfo().getViewport();
    }
    return nvrhi::Viewport(static_cast<float>(rect.left), static_cast<float>(rect.right), static_cast<float>(rect.top),
                           static_cast<float>(rect.bottom), 0.0f, 1.0f);
}

void IndirectMeshPass::Draw(const rendercore::RdgPassContext& pass, const RendererContext& context,
                            const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                            const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                            const SceneDrawLists& lists, const TexelRect& rect)
{
    if (bindings.Get() == nullptr)
    {
        return;
    }
    if (lists.HasInstances())
    {
        DrawInstances(pass, context, bindings, pipelines, programs, scene, meshes, lists.instances, rect);
    }
    if (lists.HasClusters())
    {
        DrawClusters(pass, context, bindings, pipelines, programs, scene, lists.clusters, rect);
    }
}

void IndirectMeshPass::DrawInstances(const rendercore::RdgPassContext& pass, const RendererContext& context,
                                     const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                                     const MaterialPrograms& programs, const GpuScene& scene, const MeshTables& meshes,
                                     const InstanceDrawLists& lists, const TexelRect& rect)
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
    nvrhi::IBindingSet* const set = context.bindingSets.Get(setDesc, *pipelines.instanceLayout);
    if (set == nullptr)
    {
        return;
    }

    nvrhi::ICommandList& commands = pass.GetCommandList();
    nvrhi::IFramebuffer& framebuffer = pass.GetFramebuffer();
    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(GetViewport(framebuffer, rect));
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(bindings.Get());
    state.bindings.push_back(set);
    state.indexBuffer =
        nvrhi::IndexBufferBinding().setBuffer(meshes.GetIndexBuffer()).setFormat(nvrhi::Format::R32_UINT);
    state.indirectParams = &commandBuffer;
    const std::span<const DrawBatches::Range> ranges = batches.GetBucketRanges();
    for (std::uint32_t bucket = 0; bucket < ranges.size(); ++bucket)
    {
        const DrawBatches::Range& range = ranges[bucket];
        if (range.count == 0)
        {
            continue;
        }
        const BucketPipelines used = GetBucketPipelines(pipelines, programs, bucket);
        nvrhi::IGraphicsPipeline* const pipeline = GetPipeline(context, used.set.instances[used.variant]);
        if (pipeline == nullptr)
        {
            continue;
        }
        state.pipeline = pipeline;
        commands.setGraphicsState(state);
        const DrawListConstants constants{bucket};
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
                                    const SceneBindings& bindings, const MeshPassPipelines& pipelines,
                                    const MaterialPrograms& programs, const GpuScene& scene,
                                    const ClusterDrawLists& lists, const TexelRect& rect)
{
    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kVisibleClustersSlot, &pass.GetBuffer(lists.clusters)))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(kBucketsSlot, &pass.GetBuffer(lists.buckets)))
        .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(DrawListConstants)));
    nvrhi::IBindingSet* const set = context.bindingSets.Get(setDesc, *pipelines.clusterLayout);
    if (set == nullptr)
    {
        return;
    }

    nvrhi::ICommandList& commands = pass.GetCommandList();
    nvrhi::IFramebuffer& framebuffer = pass.GetFramebuffer();
    nvrhi::IBuffer& arguments = pass.GetBuffer(lists.arguments);
    // The CPU only knows which buckets may have clusters: without them, the call draws nothing.
    const std::span<const DrawBatches::Range> ranges = scene.GetBatches().GetBucketRanges();
    if (lists.backend == ClusterBackend::MeshShader)
    {
        nvrhi::MeshletState state;
        state.framebuffer = &framebuffer;
        state.viewport.addViewportAndScissorRect(GetViewport(framebuffer, rect));
        context.tables.AddSets(state.bindings);
        state.bindings.push_back(bindings.Get());
        state.bindings.push_back(set);
        state.indirectParams = &arguments;
        for (std::uint32_t bucket = 0; bucket < ranges.size(); ++bucket)
        {
            if (ranges[bucket].count == 0)
            {
                continue;
            }
            const BucketPipelines used = GetBucketPipelines(pipelines, programs, bucket);
            // The back faces first, if they go apart.
            for (const auto* const ids : {&used.set.clusterBackMeshes, &used.set.clusterMeshes})
            {
                state.pipeline = GetPipeline(context, (*ids)[used.variant]);
                if (state.pipeline == nullptr)
                {
                    continue;
                }
                commands.setMeshletState(state);
                const DrawListConstants constants{bucket};
                commands.setPushConstants(&constants, sizeof(constants));
                commands.dispatchMeshIndirect(
                    bucket * static_cast<std::uint32_t>(sizeof(nvrhi::DispatchIndirectArguments)), 1);
            }
        }
        return;
    }

    nvrhi::GraphicsState state;
    state.framebuffer = &framebuffer;
    state.viewport.addViewportAndScissorRect(GetViewport(framebuffer, rect));
    context.tables.AddSets(state.bindings);
    state.bindings.push_back(bindings.Get());
    state.bindings.push_back(set);
    state.indexBuffer =
        nvrhi::IndexBufferBinding().setBuffer(&pass.GetBuffer(lists.indices)).setFormat(nvrhi::Format::R32_UINT);
    state.indirectParams = &arguments;
    for (std::uint32_t bucket = 0; bucket < ranges.size(); ++bucket)
    {
        if (ranges[bucket].count == 0)
        {
            continue;
        }
        const BucketPipelines used = GetBucketPipelines(pipelines, programs, bucket);
        for (const auto* const ids : {&used.set.clusterBackIndices, &used.set.clusterIndices})
        {
            state.pipeline = GetPipeline(context, (*ids)[used.variant]);
            if (state.pipeline == nullptr)
            {
                continue;
            }
            commands.setGraphicsState(state);
            const DrawListConstants constants{bucket};
            commands.setPushConstants(&constants, sizeof(constants));
            commands.drawIndexedIndirect(
                bucket * static_cast<std::uint32_t>(sizeof(nvrhi::DrawIndexedIndirectArguments)), 1);
        }
    }
}

} // namespace reality::renderer
