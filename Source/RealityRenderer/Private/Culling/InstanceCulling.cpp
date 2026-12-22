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

// The bindings of Shaders/Culling/InstanceCulling.hlsl.
constexpr std::uint32_t kConstantsSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kCommandsSlot = kConstantsSlot + 1;
constexpr std::uint32_t kVisibleDrawsSlot = kConstantsSlot + 2;
constexpr std::uint32_t kCountersSlot = kConstantsSlot + 3;
constexpr std::uint32_t kPushConstantsSlot = kConstantsSlot + 4;

// The constants of the shader with the same names.
constexpr std::uint32_t kThreadCount = 64;
constexpr std::uint32_t kMaxGroupsX = 65535;
static_assert(core::MeshFormat::kMaxLodCount == 8, "Change MAX_LOD_COUNT of InstanceCulling.hlsl");

constexpr std::uint32_t kMaxViewsPerFrame = 8;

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

    nvrhi::BindingLayoutDesc desc;
    desc.visibility = nvrhi::ShaderType::Compute;
    desc.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(kConstantsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(kCommandsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(kVisibleDrawsSlot))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(kCountersSlot))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(kPushConstantsSlot, sizeof(InstanceCullingLimits)));
    culling->m_layout = GpuFactory::CreateLayout(context.device, desc);
    if (!culling->m_constantsBuffer || !culling->m_layout)
    {
        return nullptr;
    }

    rendercore::ComputePipelineRequest request;
    request.shader = {"Culling/InstanceCulling", "AllCS", nvrhi::ShaderType::Compute, {}};
    context.tables.AddLayouts(request.bindingLayouts);
    request.bindingLayouts.push_back(bindings.GetLayout());
    request.bindingLayouts.push_back(culling->m_layout);
    culling->m_allPipeline = context.pipelines.RequestNow(request);
    if (context.pipelines.GetStatus(culling->m_allPipeline) != rendercore::PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderer, Error, "The pipeline of the culling of instances could not be created");
        return nullptr;
    }
    return culling;
}

InstanceDrawLists InstanceCulling::AddPasses(rendercore::RenderGraph& graph, const GpuScene& scene,
                                             const SceneBufferIds& sceneBuffers, const CullingView& view,
                                             CullingPhase phase, const HzbView& hzb, const InstanceDrawLists* /*first*/,
                                             rendercore::RdgBufferId counters)
{
    using rendercore::RdgAccess;
    using rendercore::RdgBufferId;
    using rendercore::RdgLoad;
    using rendercore::RdgPassContext;
    using rendercore::RdgPassKind;
    REALITY_ASSERT_MSG(phase == CullingPhase::Single || !hzb.IsValid(), "Occlusion: Ticket 7.3");
    REALITY_ASSERT_MSG(!view.isUsingClusters, "Clusters: Ticket 7.5");

    InstanceDrawLists lists;
    // Without the HZB, the first phase defers nothing: the second one has nothing to do.
    if (phase == CullingPhase::Second || scene.GetSlotCount() == 0)
    {
        return lists;
    }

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

    // The shader always counts: without somebody who wants it, in a buffer whose contents do not matter.
    const bool isCounting = counters != RdgBufferId::Invalid;
    const RdgBufferId usedCounters =
        isCounting ? counters : graph.CreateBuffer("Culling.UnusedCounters", MakeBufferDesc(1, sizeof(CullingCounters)));

    rendercore::RdgPassBuilder pass = graph.AddPass("InstanceCulling", RdgPassKind::Compute);
    sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
    pass.Write(commandBuffer, RdgAccess::Uav, commands.empty() ? RdgLoad::Discard : RdgLoad::Keep);
    pass.Write(visibleDraws, RdgAccess::Uav, RdgLoad::Discard);
    pass.Write(usedCounters, RdgAccess::Uav, isCounting ? RdgLoad::Keep : RdgLoad::Discard);
    pass.Execute([this, &scene, view, commandBuffer, visibleDraws, usedCounters](const RdgPassContext& context) {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(kConstantsSlot, m_constantsBuffer))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(kCommandsSlot, &context.GetBuffer(commandBuffer)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(kVisibleDrawsSlot, &context.GetBuffer(visibleDraws)))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(kCountersSlot, &context.GetBuffer(usedCounters)))
            .addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(InstanceCullingLimits)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(setDesc, *m_layout);
        nvrhi::IComputePipeline* const pipeline = m_context.pipelines.Get(m_allPipeline);
        if (set == nullptr || pipeline == nullptr || m_bindings.Get() == nullptr)
        {
            return; // The commands have no instances: nothing is drawn.
        }

        const DrawBatches& usedBatches = scene.GetBatches();
        const auto slotCount =
            static_cast<std::uint32_t>(std::min(std::size_t{scene.GetSlotCount()}, scene.GetInstances().size()));
        const CullingConstants constants = view.MakeConstants(slotCount, HzbView{}, false);
        InstanceCullingLimits limits;
        limits.commandCount = static_cast<std::uint32_t>(usedBatches.GetCommands().size());
        limits.visibleDrawCount = usedBatches.GetVisibleCapacity();
        limits.drawCount = static_cast<std::uint32_t>(scene.GetDraws().size());
        limits.batchCount = static_cast<std::uint32_t>(usedBatches.GetCommandIndices().size());
        limits.meshCount = m_bindings.GetCapacity(SceneBindings::kMeshesSlot);
        limits.lodCount = m_bindings.GetCapacity(SceneBindings::kLodsSlot);

        nvrhi::ICommandList& commandList = context.GetCommandList();
        commandList.writeBuffer(m_constantsBuffer, &constants, sizeof(constants));
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_bindings.Get());
        state.bindings.push_back(set);
        commandList.setComputeState(state);
        commandList.setPushConstants(&limits, sizeof(limits));
        const std::uint32_t groups = slotCount / kThreadCount + (slotCount % kThreadCount != 0 ? 1u : 0u);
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
