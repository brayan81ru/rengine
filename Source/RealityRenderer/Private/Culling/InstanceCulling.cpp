#include "Culling/InstanceCulling.h"

#include "Culling/CullingView.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Hzb/HzbView.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/CullingConstants.h"
#include "ShaderTypes/CullingCounters.h"
#include "ShaderTypes/GpuMeshData.h"
#include "ShaderTypes/InstanceCullingLimits.h"
#include "ShaderTypes/VisibleDraw.h"
#include "ShaderTypes/WorkQueueHeader.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Culling/InstanceCulling.h>

#include <nvrhi/utils.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>

namespace reality::renderer
{
namespace
{

namespace layout = shaderlayout::Culling::InstanceCulling;
static_assert(layout::CullingConstants::Matches<CullingConstants>());
static_assert(layout::CullingCounters::Matches<CullingCounters>());
static_assert(layout::DrawArguments::Matches<nvrhi::DrawIndexedIndirectArguments>());
static_assert(layout::GpuInstanceData::Matches<GpuInstanceData>());
static_assert(layout::GpuMeshData::Matches<GpuMeshData>());
static_assert(layout::InstanceCullingLimits::Matches<InstanceCullingLimits>());
static_assert(layout::InstanceDrawData::Matches<InstanceDrawData>());
static_assert(layout::VisibleDraw::Matches<VisibleDraw>());
static_assert(layout::WorkQueueHeader::Matches<WorkQueueHeader>());

// The bindings of Shaders/Culling/InstanceCulling.hlsl.
constexpr std::uint32_t kConstantsSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kCommandsSlot = kConstantsSlot + 1;
constexpr std::uint32_t kVisibleDrawsSlot = kConstantsSlot + 2;
constexpr std::uint32_t kCountersSlot = kConstantsSlot + 3;
constexpr std::uint32_t kHzbSlot = kConstantsSlot + 4;
constexpr std::uint32_t kDeferredSlot = kConstantsSlot + 5;
constexpr std::uint32_t kDeferredHeaderSlot = kConstantsSlot + 6;
constexpr std::uint32_t kClusterInstancesSlot = kConstantsSlot + 7;
constexpr std::uint32_t kClusterInstancesHeaderSlot = kConstantsSlot + 8;
constexpr std::uint32_t kPushConstantsSlot = kConstantsSlot + 9;

// The constants of the shader with the same names.
constexpr std::uint32_t kThreadCount = 64;
constexpr std::uint32_t kMaxGroupsX = 65535;
static_assert(core::MeshFormat::kMaxLodCount == 8, "Change MAX_LOD_COUNT of InstanceCulling.hlsl");

// Rounded up, so that a scene that changes does not ask for other buffers, and other sets, in each frame.
rendercore::RdgBufferDesc MakeBufferDesc(std::size_t count, std::size_t stride) noexcept
{
    rendercore::RdgBufferDesc desc;
    desc.byteSize = std::bit_ceil(std::max(std::uint64_t{count}, std::uint64_t{1})) * stride;
    desc.structStride = static_cast<std::uint32_t>(stride);
    return desc;
}

} // namespace

InstanceCulling::InstanceCulling(const RendererContext& context, const SceneBindings& bindings) noexcept
    : m_context(context)
    , m_bindings(bindings)
{
}

std::unique_ptr<InstanceCulling> InstanceCulling::Create(const RendererContext& context, const SceneBindings& bindings)
{
    std::unique_ptr<InstanceCulling> culling(new InstanceCulling(context, bindings));
    culling->m_constantsBuffer = GpuFactory::CreateBuffer(
        context.device, nvrhi::utils::CreateVolatileConstantBufferDesc(
                            static_cast<std::uint32_t>(sizeof(CullingConstants)), "Culling",
                            (rhi::FramesInFlight::kMaxCount + 1) * kMaxViewsPerFrame));

    using Item = nvrhi::BindingLayoutItem;
    const auto createLayout = [&context](std::initializer_list<Item> items) {
        nvrhi::BindingLayoutDesc desc;
        desc.visibility = nvrhi::ShaderType::Compute;
        desc.addItem(Item::VolatileConstantBuffer(kConstantsSlot))
            .addItem(Item::StructuredBuffer_UAV(kCommandsSlot))
            .addItem(Item::StructuredBuffer_UAV(kVisibleDrawsSlot))
            .addItem(Item::StructuredBuffer_UAV(kCountersSlot));
        for (const Item& item : items)
        {
            desc.addItem(item);
        }
        desc.addItem(Item::StructuredBuffer_UAV(kClusterInstancesSlot))
            .addItem(Item::StructuredBuffer_UAV(kClusterInstancesHeaderSlot));
        desc.addItem(Item::PushConstants(kPushConstantsSlot, sizeof(InstanceCullingLimits)));
        return GpuFactory::CreateLayout(context.device, desc);
    };
    culling->m_layout = createLayout({});
    culling->m_firstLayout =
        createLayout({Item::Texture_SRV(kHzbSlot), Item::StructuredBuffer_UAV(kDeferredSlot),
                      Item::StructuredBuffer_UAV(kDeferredHeaderSlot)});
    culling->m_deferredLayout =
        createLayout({Item::Texture_SRV(kHzbSlot), Item::StructuredBuffer_SRV(kDeferredSlot),
                      Item::StructuredBuffer_SRV(kDeferredHeaderSlot)});
    if (!culling->m_constantsBuffer || !culling->m_layout || !culling->m_firstLayout || !culling->m_deferredLayout)
    {
        return nullptr;
    }

    const auto createPipeline = [&](const char* entry, const nvrhi::BindingLayoutHandle& layout,
                                    rendercore::ComputePipelineId& id) {
        rendercore::ComputePipelineRequest request;
        request.shader = {"Culling/InstanceCulling", entry, nvrhi::ShaderType::Compute, {}};
        context.tables.AddLayouts(request.bindingLayouts);
        request.bindingLayouts.push_back(bindings.GetLayout());
        request.bindingLayouts.push_back(layout);
        id = context.pipelines.RequestNow(request);
        return context.pipelines.GetStatus(id) == rendercore::PipelineStatus::Ready;
    };
    if (!createPipeline("AllCS", culling->m_layout, culling->m_allPipeline)
        || !createPipeline("FirstCS", culling->m_firstLayout, culling->m_firstPipeline)
        || !createPipeline("DeferredCS", culling->m_deferredLayout, culling->m_deferredPipeline))
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the culling of instances could not be created");
        return nullptr;
    }
    return culling;
}

InstanceDrawLists InstanceCulling::AddPasses(rendercore::RenderGraph& graph, const GpuScene& scene,
                                             const SceneBufferIds& sceneBuffers, const CullingView& view,
                                             CullingPhase phase, const HzbView& hzb, const InstanceDrawLists* first,
                                             rendercore::RdgBufferId counters)
{
    using rendercore::RdgAccess;
    using rendercore::RdgBufferId;
    using rendercore::RdgLoad;
    using rendercore::RdgPassContext;
    using rendercore::RdgPassKind;
    REALITY_ASSERT_MSG((phase == CullingPhase::Second) == (first != nullptr), "The lists of the first phase");

    InstanceDrawLists lists;
    const auto slotCount =
        static_cast<std::uint32_t>(std::min(std::size_t{scene.GetSlotCount()}, scene.GetInstances().size()));
    if (slotCount == 0)
    {
        return lists;
    }
    const bool isFirst = phase == CullingPhase::First && hzb.IsValid();
    const bool isSecond = phase == CullingPhase::Second;
    if (isSecond
        && (first == nullptr || first->deferredInstances == RdgBufferId::Invalid
            || first->deferredInstancesHeader == RdgBufferId::Invalid))
    {
        return lists; // The first one drew everything.
    }
    REALITY_ASSERT_MSG(!isSecond || hzb.IsValid(), "What was deferred would not be drawn");

    const DrawBatches& batches = scene.GetBatches();
    const std::span<const nvrhi::DrawIndexedIndirectArguments> commands = batches.GetCommands();
    const RdgBufferId commandBuffer =
        graph.CreateBuffer("Culling.Commands", MakeBufferDesc(commands.size(), sizeof(commands[0])));
    const RdgBufferId visibleDraws =
        graph.CreateBuffer("Culling.VisibleDraws", MakeBufferDesc(batches.GetVisibleCapacity(), sizeof(VisibleDraw)));

    // Everything of the commands but instanceCount, which starts at 0. All of them, so that nothing that is drawn has
    // the contents of another buffer.
    if (!commands.empty())
    {
        graph.AddPass("InstanceCulling.Commands", RdgPassKind::Copy)
            .Write(commandBuffer, RdgAccess::CopyWrite, RdgLoad::Discard)
            .Execute([commands, commandBuffer](const RdgPassContext& context) {
                context.GetCommandList().writeBuffer(&context.GetBuffer(commandBuffer), commands.data(),
                                                     commands.size_bytes());
            });
    }

    // The lists of instances, with room for every slot, and their headers without items nor groups. The shader always has
    // the one of clusters: if the view does not use them, nobody goes through it.
    const std::uint32_t listCapacity = std::min(slotCount, WorkQueueHeader::kMaxCapacity);
    const std::uint32_t clusterCapacity = view.isUsingClusters ? listCapacity : 0;
    const RdgBufferId clusterInstances =
        graph.CreateBuffer("Culling.ClusterInstances", MakeBufferDesc(clusterCapacity, sizeof(std::uint32_t)));
    const RdgBufferId clusterHeader =
        graph.CreateBuffer("Culling.ClusterInstancesHeader", MakeBufferDesc(1, sizeof(WorkQueueHeader)));
    if (view.isUsingClusters)
    {
        lists.clusterInstances = clusterInstances;
        lists.clusterInstancesHeader = clusterHeader;
    }
    RdgBufferId deferred = RdgBufferId::Invalid;
    RdgBufferId deferredHeader = RdgBufferId::Invalid;
    if (isFirst)
    {
        deferred = graph.CreateBuffer("Culling.Deferred", MakeBufferDesc(listCapacity, sizeof(std::uint32_t)));
        deferredHeader = graph.CreateBuffer("Culling.DeferredHeader", MakeBufferDesc(1, sizeof(WorkQueueHeader)));
        lists.deferredInstances = deferred;
        lists.deferredInstancesHeader = deferredHeader;
    }
    else if (isSecond)
    {
        deferred = first->deferredInstances;
        deferredHeader = first->deferredInstancesHeader;
    }
    rendercore::RdgPassBuilder headerPass = graph.AddPass("InstanceCulling.Headers", RdgPassKind::Copy);
    headerPass.Write(clusterHeader, RdgAccess::CopyWrite, RdgLoad::Discard);
    if (isFirst)
    {
        headerPass.Write(deferredHeader, RdgAccess::CopyWrite, RdgLoad::Discard);
    }
    headerPass.Execute([clusterHeader, deferredHeader, isFirst](const RdgPassContext& context) {
        const WorkQueueHeader empty{};
        context.GetCommandList().writeBuffer(&context.GetBuffer(clusterHeader), &empty, sizeof(empty));
        if (isFirst)
        {
            context.GetCommandList().writeBuffer(&context.GetBuffer(deferredHeader), &empty, sizeof(empty));
        }
    });

    // The shader always counts: without somebody who wants it, in a buffer whose contents do not matter.
    const bool isCounting = counters != RdgBufferId::Invalid;
    const RdgBufferId usedCounters =
        isCounting ? counters : graph.CreateBuffer("Culling.UnusedCounters", MakeBufferDesc(1, sizeof(CullingCounters)));

    const std::uint32_t constantsIndex = m_nextConstants;
    m_nextConstants = (m_nextConstants + 1) % kMaxViewsPerFrame;
    m_constants[constantsIndex] = view.MakeConstants(slotCount, isFirst || isSecond ? hzb : HzbView{}, isFirst);

    rendercore::RdgPassBuilder pass =
        graph.AddPass(isSecond ? "InstanceCulling.Second" : "InstanceCulling", RdgPassKind::Compute);
    sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
    pass.Write(commandBuffer, RdgAccess::Uav, commands.empty() ? RdgLoad::Discard : RdgLoad::Keep);
    pass.Write(visibleDraws, RdgAccess::Uav, RdgLoad::Discard);
    pass.Write(usedCounters, RdgAccess::Uav, isCounting ? RdgLoad::Keep : RdgLoad::Discard);
    pass.Write(clusterInstances, RdgAccess::Uav, RdgLoad::Discard);
    pass.Write(clusterHeader, RdgAccess::Uav, RdgLoad::Keep);
    if (isFirst)
    {
        pass.Read(hzb.texture, RdgAccess::NonPixelShaderRead);
        pass.Write(deferred, RdgAccess::Uav, RdgLoad::Discard);
        pass.Write(deferredHeader, RdgAccess::Uav, RdgLoad::Keep);
    }
    else if (isSecond)
    {
        pass.Read(hzb.texture, RdgAccess::NonPixelShaderRead);
        pass.Read(deferred, RdgAccess::NonPixelShaderRead);
        pass.Read(deferredHeader, RdgAccess::NonPixelShaderRead);
        pass.Read(deferredHeader, RdgAccess::IndirectRead);
    }
    pass.Execute([this, &scene, commandBuffer, visibleDraws, usedCounters, deferred, deferredHeader,
                  clusterInstances, clusterHeader, hzbTexture = hzb.texture, constantsIndex, listCapacity,
                  clusterCapacity, isFirst, isSecond](const RdgPassContext& context) {
        using SetItem = nvrhi::BindingSetItem;
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(SetItem::ConstantBuffer(kConstantsSlot, m_constantsBuffer))
            .addItem(SetItem::StructuredBuffer_UAV(kCommandsSlot, &context.GetBuffer(commandBuffer)))
            .addItem(SetItem::StructuredBuffer_UAV(kVisibleDrawsSlot, &context.GetBuffer(visibleDraws)))
            .addItem(SetItem::StructuredBuffer_UAV(kCountersSlot, &context.GetBuffer(usedCounters)));
        if (isFirst)
        {
            setDesc.addItem(SetItem::Texture_SRV(kHzbSlot, &context.GetTexture(hzbTexture)))
                .addItem(SetItem::StructuredBuffer_UAV(kDeferredSlot, &context.GetBuffer(deferred)))
                .addItem(SetItem::StructuredBuffer_UAV(kDeferredHeaderSlot, &context.GetBuffer(deferredHeader)));
        }
        else if (isSecond)
        {
            setDesc.addItem(SetItem::Texture_SRV(kHzbSlot, &context.GetTexture(hzbTexture)))
                .addItem(SetItem::StructuredBuffer_SRV(kDeferredSlot, &context.GetBuffer(deferred)))
                .addItem(SetItem::StructuredBuffer_SRV(kDeferredHeaderSlot, &context.GetBuffer(deferredHeader)));
        }
        setDesc.addItem(SetItem::StructuredBuffer_UAV(kClusterInstancesSlot, &context.GetBuffer(clusterInstances)))
            .addItem(SetItem::StructuredBuffer_UAV(kClusterInstancesHeaderSlot, &context.GetBuffer(clusterHeader)));
        setDesc.addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(InstanceCullingLimits)));
        nvrhi::IBindingLayout& layout = isFirst ? *m_firstLayout : isSecond ? *m_deferredLayout : *m_layout;
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(setDesc, layout);
        nvrhi::IComputePipeline* const pipeline =
            m_context.pipelines.Get(isFirst ? m_firstPipeline : isSecond ? m_deferredPipeline : m_allPipeline);
        if (set == nullptr || pipeline == nullptr || m_bindings.Get() == nullptr)
        {
            return; // The commands have no instances: nothing is drawn. The headers have no groups.
        }

        const DrawBatches& usedBatches = scene.GetBatches();
        const CullingConstants& constants = m_constants[constantsIndex];
        InstanceCullingLimits limits;
        limits.commandCount = static_cast<std::uint32_t>(usedBatches.GetCommands().size());
        limits.visibleDrawCount = usedBatches.GetVisibleCapacity();
        limits.drawCount = static_cast<std::uint32_t>(scene.GetDraws().size());
        limits.batchCount = static_cast<std::uint32_t>(usedBatches.GetCommandIndices().size());
        limits.meshCount = m_bindings.GetCapacity(SceneBindings::kMeshesSlot);
        limits.lodCount = m_bindings.GetCapacity(SceneBindings::kLodsSlot);
        limits.deferredCount = listCapacity;
        limits.clusterInstanceCount = clusterCapacity;

        nvrhi::ICommandList& commandList = context.GetCommandList();
        commandList.writeBuffer(m_constantsBuffer, &constants, sizeof(constants));
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_bindings.Get());
        state.bindings.push_back(set);
        state.indirectParams = isSecond ? &context.GetBuffer(deferredHeader) : nullptr;
        commandList.setComputeState(state);
        commandList.setPushConstants(&limits, sizeof(limits));
        if (isSecond)
        {
            commandList.dispatchIndirect(0);
            return;
        }
        const std::uint32_t slots = constants.instanceCount;
        const std::uint32_t groups = slots / kThreadCount + (slots % kThreadCount != 0 ? 1u : 0u);
        // More than a row only with more than 4 million slots. The shader ignores what is left of the last one.
        commandList.dispatch(std::min(groups, kMaxGroupsX), (groups + kMaxGroupsX - 1) / kMaxGroupsX);
    });

    if (!commands.empty())
    {
        lists.commands = commandBuffer;
        lists.visibleDraws = visibleDraws;
    }
    return lists;
}

} // namespace reality::renderer
