#include "Meshlets/ClusterCulling.h"

#include "Culling/CullingView.h"
#include "Culling/InstanceDrawLists.h"
#include "Deferred/MeshPipelineVariant.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "Hzb/HzbView.h"
#include "Meshlets/MeshletSettings.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/ClusterBucketCount.h"
#include "ShaderTypes/ClusterWorkItem.h"
#include "ShaderTypes/CullingCounters.h"
#include "ShaderTypes/WorkQueueHeader.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/MeshClusterFormat.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <ShaderLayouts/Meshlets/ClusterBuckets.h>
#include <ShaderLayouts/Meshlets/ClusterCulling.h>
#include <ShaderLayouts/Meshlets/ClusterTraversal.h>
#include <ShaderLayouts/Meshlets/ClusterTriangles.h>

#include <nvrhi/utils.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>

namespace reality::renderer
{
namespace
{

using Item = nvrhi::BindingLayoutItem;
using SetItem = nvrhi::BindingSetItem;
using rendercore::RdgAccess;
using rendercore::RdgBufferId;
using rendercore::RdgLoad;
using rendercore::RdgPassContext;
using rendercore::RdgPassKind;

static_assert(shaderlayout::Meshlets::ClusterTraversal::ClusterCullingLimits::Matches<ClusterCullingLimits>());
static_assert(shaderlayout::Meshlets::ClusterTraversal::ClusterWorkItem::Matches<ClusterWorkItem>());
static_assert(shaderlayout::Meshlets::ClusterTraversal::CullingConstants::Matches<CullingConstants>());
static_assert(shaderlayout::Meshlets::ClusterTraversal::CullingCounters::Matches<CullingCounters>());
static_assert(shaderlayout::Meshlets::ClusterTraversal::WorkQueueHeader::Matches<WorkQueueHeader>());
static_assert(shaderlayout::Meshlets::ClusterCulling::ClusterBucketCount::Matches<ClusterBucketCount>());

// The bindings of Shaders/Meshlets/ClusterTraversal.hlsl.
constexpr std::uint32_t kConstantsSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kInputSlot = kConstantsSlot + 1;
constexpr std::uint32_t kInputHeaderSlot = kConstantsSlot + 2;
constexpr std::uint32_t kNodesSlot = kConstantsSlot + 3;
constexpr std::uint32_t kNodesHeaderSlot = kConstantsSlot + 4;
constexpr std::uint32_t kCandidatesSlot = kConstantsSlot + 5;
constexpr std::uint32_t kCandidatesHeaderSlot = kConstantsSlot + 6;
constexpr std::uint32_t kTraversalCountersSlot = kConstantsSlot + 7;

// Those of ClusterCulling.hlsl, which also has the first three.
constexpr std::uint32_t kVisibleSlot = kConstantsSlot + 3;
constexpr std::uint32_t kVisibleHeaderSlot = kConstantsSlot + 4;
constexpr std::uint32_t kBucketCountsSlot = kConstantsSlot + 5;
constexpr std::uint32_t kCountersSlot = kConstantsSlot + 6;
constexpr std::uint32_t kHzbSlot = kConstantsSlot + 7;
constexpr std::uint32_t kDeferredSlot = kConstantsSlot + 8;
constexpr std::uint32_t kDeferredHeaderSlot = kConstantsSlot + 9;

// Those of ClusterBuckets.hlsl.
constexpr std::uint32_t kUnsortedSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kUnsortedHeaderSlot = kUnsortedSlot + 1;
constexpr std::uint32_t kPlacesSlot = kUnsortedSlot + 2;
constexpr std::uint32_t kBucketsSlot = kUnsortedSlot + 3;
constexpr std::uint32_t kArgumentsSlot = kUnsortedSlot + 4;
constexpr std::uint32_t kSortedSlot = kUnsortedSlot + 5;

// Those of ClusterTriangles.hlsl.
constexpr std::uint32_t kTriangleClustersSlot = SceneBindings::kFirstPassSlot;
constexpr std::uint32_t kTriangleHeaderSlot = kTriangleClustersSlot + 1;
constexpr std::uint32_t kTriangleArgumentsSlot = kTriangleClustersSlot + 2;
constexpr std::uint32_t kTrianglePlacesSlot = kTriangleClustersSlot + 3;
constexpr std::uint32_t kTriangleIndicesSlot = kTriangleClustersSlot + 4;
constexpr std::uint32_t kTriangleCountersSlot = kTriangleClustersSlot + 5;

constexpr std::uint32_t kPushConstantsSlot = SceneBindings::kFirstPassSlot + 10; // In all of them.

// The constants of the shaders with the same names.
constexpr std::uint32_t kBucketCount = MeshPipelineVariant::kCount;
static_assert(kBucketCount == 8, "Change CLUSTER_BUCKET_COUNT of ClusterQueue.hlsli");
static_assert(MeshPipelineVariant{false, true, false}.ToIndex() == 2, "Change CLUSTER_BUCKET_TWO_SIDED");
static_assert(ClusterDrawLists::kGroupsX == 32768, "Change CLUSTER_GROUPS_X of ClusterQueue.hlsli");
static_assert(core::MeshClusterFormat::kMaxVertices == 64 && core::MeshClusterFormat::kMaxTriangles == 124
                  && core::MeshClusterFormat::kMaxGroupClusters == 32 && core::MeshClusterFormat::kMaxNodeChildren == 8,
              "Change the limits of Cluster.hlsli");

constexpr std::uint32_t kMaxNodeDepth = core::MeshClusterFormat::kMaxNodeDepth;
// The passes of a view that write the constants: the levels, and the two lists that the second phase tests.
constexpr std::uint32_t kConstantsPerView = kMaxNodeDepth + 2;

rendercore::RdgBufferDesc MakeBufferDesc(std::uint32_t count, std::size_t stride) noexcept
{
    rendercore::RdgBufferDesc desc;
    desc.byteSize = std::uint64_t{std::max(count, 1u)} * stride;
    desc.structStride = static_cast<std::uint32_t>(stride);
    return desc;
}

// The buffers that start with zeros, or with an empty header.
struct ClearedBuffers
{
    std::array<RdgBufferId, kMaxNodeDepth + 3> headers{};
    std::uint32_t headerCount = 0;
    RdgBufferId bucketCounts = RdgBufferId::Invalid;
    RdgBufferId arguments = RdgBufferId::Invalid; // So that nothing is drawn if a later pass cannot be recorded.
    RdgBufferId buckets = RdgBufferId::Invalid;
};

void Record(const ClearedBuffers& buffers, const RdgPassContext& context)
{
    nvrhi::ICommandList& commandList = context.GetCommandList();
    const WorkQueueHeader empty{};
    for (std::uint32_t i = 0; i < buffers.headerCount; ++i)
    {
        commandList.writeBuffer(&context.GetBuffer(buffers.headers[i]), &empty, sizeof(empty));
    }
    for (const RdgBufferId id : {buffers.bucketCounts, buffers.arguments, buffers.buckets})
    {
        commandList.clearBufferUInt(&context.GetBuffer(id), 0);
    }
}

} // namespace

ClusterCulling::ClusterCulling(const RendererContext& context, const SceneBindings& bindings) noexcept
    : m_context(context)
    , m_bindings(bindings)
{
}

std::unique_ptr<ClusterCulling> ClusterCulling::Create(const RendererContext& context, const SceneBindings& bindings)
{
    std::unique_ptr<ClusterCulling> culling(new ClusterCulling(context, bindings));
    culling->m_constantsBuffer = GpuFactory::CreateBuffer(
        context.device, nvrhi::utils::CreateVolatileConstantBufferDesc(
                            static_cast<std::uint32_t>(sizeof(CullingConstants)), "Cluster culling",
                            (rhi::FramesInFlight::kMaxCount + 1) * kMaxViewsPerFrame * kConstantsPerView));

    bool isReady = culling->m_constantsBuffer != nullptr;
    const auto createLayout = [&](std::initializer_list<Item> items) {
        nvrhi::BindingLayoutDesc desc;
        desc.visibility = nvrhi::ShaderType::Compute;
        for (const Item& item : items)
        {
            desc.addItem(item);
        }
        desc.addItem(Item::PushConstants(kPushConstantsSlot, sizeof(ClusterCullingLimits)));
        nvrhi::BindingLayoutHandle layout = GpuFactory::CreateLayout(context.device, desc);
        isReady = isReady && layout;
        return layout;
    };
    culling->m_traversalLayout = createLayout(
        {Item::VolatileConstantBuffer(kConstantsSlot), Item::StructuredBuffer_SRV(kInputSlot),
         Item::StructuredBuffer_SRV(kInputHeaderSlot), Item::StructuredBuffer_UAV(kNodesSlot),
         Item::StructuredBuffer_UAV(kNodesHeaderSlot), Item::StructuredBuffer_UAV(kCandidatesSlot),
         Item::StructuredBuffer_UAV(kCandidatesHeaderSlot), Item::StructuredBuffer_UAV(kTraversalCountersSlot)});
    culling->m_clusterLayout = createLayout(
        {Item::VolatileConstantBuffer(kConstantsSlot), Item::StructuredBuffer_SRV(kInputSlot),
         Item::StructuredBuffer_SRV(kInputHeaderSlot), Item::StructuredBuffer_UAV(kVisibleSlot),
         Item::StructuredBuffer_UAV(kVisibleHeaderSlot), Item::StructuredBuffer_UAV(kBucketCountsSlot),
         Item::StructuredBuffer_UAV(kCountersSlot)});
    culling->m_firstClusterLayout = createLayout(
        {Item::VolatileConstantBuffer(kConstantsSlot), Item::StructuredBuffer_SRV(kInputSlot),
         Item::StructuredBuffer_SRV(kInputHeaderSlot), Item::StructuredBuffer_UAV(kVisibleSlot),
         Item::StructuredBuffer_UAV(kVisibleHeaderSlot), Item::StructuredBuffer_UAV(kBucketCountsSlot),
         Item::StructuredBuffer_UAV(kCountersSlot), Item::Texture_SRV(kHzbSlot),
         Item::StructuredBuffer_UAV(kDeferredSlot), Item::StructuredBuffer_UAV(kDeferredHeaderSlot)});
    culling->m_secondClusterLayout = createLayout(
        {Item::VolatileConstantBuffer(kConstantsSlot), Item::StructuredBuffer_SRV(kInputSlot),
         Item::StructuredBuffer_SRV(kInputHeaderSlot), Item::StructuredBuffer_UAV(kVisibleSlot),
         Item::StructuredBuffer_UAV(kVisibleHeaderSlot), Item::StructuredBuffer_UAV(kBucketCountsSlot),
         Item::StructuredBuffer_UAV(kCountersSlot), Item::Texture_SRV(kHzbSlot)});
    culling->m_bucketLayout = createLayout(
        {Item::StructuredBuffer_SRV(kUnsortedSlot), Item::StructuredBuffer_SRV(kUnsortedHeaderSlot),
         Item::StructuredBuffer_UAV(kPlacesSlot), Item::StructuredBuffer_UAV(kBucketsSlot),
         Item::StructuredBuffer_UAV(kArgumentsSlot), Item::StructuredBuffer_UAV(kSortedSlot)});
    culling->m_triangleLayout = createLayout(
        {Item::StructuredBuffer_SRV(kTriangleClustersSlot), Item::StructuredBuffer_SRV(kTriangleHeaderSlot),
         Item::StructuredBuffer_SRV(kTriangleArgumentsSlot), Item::StructuredBuffer_UAV(kTrianglePlacesSlot),
         Item::StructuredBuffer_UAV(kTriangleIndicesSlot), Item::StructuredBuffer_UAV(kTriangleCountersSlot)});
    if (!isReady)
    {
        return nullptr;
    }

    const auto createPipeline = [&](const char* shader, const char* entry, const nvrhi::BindingLayoutHandle& layout) {
        rendercore::ComputePipelineRequest request;
        request.shader = {shader, entry, nvrhi::ShaderType::Compute, {}};
        context.tables.AddLayouts(request.bindingLayouts);
        request.bindingLayouts.push_back(bindings.GetLayout());
        request.bindingLayouts.push_back(layout);
        const rendercore::ComputePipelineId id = context.pipelines.RequestNow(request);
        isReady = context.pipelines.GetStatus(id) == rendercore::PipelineStatus::Ready && isReady;
        return id;
    };
    culling->m_rootPipeline = createPipeline("Meshlets/ClusterTraversal", "RootCS", culling->m_traversalLayout);
    culling->m_nodePipeline = createPipeline("Meshlets/ClusterTraversal", "NodeCS", culling->m_traversalLayout);
    culling->m_clusterPipeline = createPipeline("Meshlets/ClusterCulling", "AllCS", culling->m_clusterLayout);
    culling->m_firstClusterPipeline = createPipeline("Meshlets/ClusterCulling", "FirstCS", culling->m_firstClusterLayout);
    culling->m_secondClusterPipeline =
        createPipeline("Meshlets/ClusterCulling", "SecondCS", culling->m_secondClusterLayout);
    culling->m_bucketPipeline = createPipeline("Meshlets/ClusterBuckets", "BucketCS", culling->m_bucketLayout);
    culling->m_scatterPipeline = createPipeline("Meshlets/ClusterBuckets", "ScatterCS", culling->m_bucketLayout);
    culling->m_trianglePipeline = createPipeline("Meshlets/ClusterTriangles", "TriangleCS", culling->m_triangleLayout);
    if (!isReady)
    {
        REALITY_LOG(LogRenderer, Error, "The pipelines of the culling of clusters could not be created");
        return nullptr;
    }
    return culling;
}

bool ClusterCulling::SetState(const RdgPassContext& pass, rendercore::ComputePipelineId pipeline,
                              nvrhi::IBindingSet* set, nvrhi::IBuffer* header, const ViewData& view,
                              std::uint32_t inputCapacity, bool isRetest) const
{
    nvrhi::ComputeState state;
    state.pipeline = m_context.pipelines.Get(pipeline);
    if (state.pipeline == nullptr || set == nullptr || m_bindings.Get() == nullptr)
    {
        return false;
    }
    m_context.tables.AddSets(state.bindings);
    state.bindings.push_back(m_bindings.Get());
    state.bindings.push_back(set);
    state.indirectParams = header;

    ClusterCullingLimits limits = view.limits;
    limits.instanceCount = m_bindings.GetCapacity(SceneBindings::kInstancesSlot);
    limits.meshCount = m_bindings.GetCapacity(SceneBindings::kMeshesSlot);
    limits.nodeCount = m_bindings.GetCapacity(SceneBindings::kNodesSlot);
    limits.groupCount = m_bindings.GetCapacity(SceneBindings::kGroupsSlot);
    limits.clusterCount = m_bindings.GetCapacity(SceneBindings::kClustersSlot);
    limits.drawCount = m_bindings.GetCapacity(SceneBindings::kDrawsSlot);
    limits.inputCapacity = inputCapacity;
    limits.options |= isRetest ? ClusterCullingLimits::kOptionRetest : 0u;

    nvrhi::ICommandList& commandList = pass.GetCommandList();
    commandList.setComputeState(state);
    commandList.setPushConstants(&limits, sizeof(limits));
    return true;
}

ClusterDrawLists ClusterCulling::AddPasses(rendercore::RenderGraph& graph, const SceneBufferIds& sceneBuffers,
                                           const InstanceDrawLists& instances, const CullingView& view,
                                           const MeshletSettings& settings, CullingPhase phase, const HzbView& hzb,
                                           const ClusterDrawLists* first, std::uint32_t nodeDepth,
                                           RdgBufferId counters)
{
    REALITY_ASSERT_MSG((phase == CullingPhase::Second) == (first != nullptr), "The lists of the first phase");
    REALITY_ASSERT(nodeDepth <= kMaxNodeDepth);
    ClusterDrawLists lists;
    lists.backend = settings.backend;
    if (nodeDepth == 0 || nodeDepth > kMaxNodeDepth || instances.clusterInstances == RdgBufferId::Invalid
        || instances.clusterInstancesHeader == RdgBufferId::Invalid)
    {
        return lists;
    }
    const bool isFirst = phase == CullingPhase::First && hzb.IsValid();
    const bool isSecond = phase == CullingPhase::Second;
    REALITY_ASSERT_MSG(!isSecond || hzb.IsValid(), "What was deferred would not be drawn");
    const bool isMeshShader = settings.backend == ClusterBackend::MeshShader;

    const std::uint32_t viewIndex = m_nextView;
    m_nextView = (m_nextView + 1) % kMaxViewsPerFrame;
    ViewData& data = m_views[viewIndex];
    data.constants = view.MakeConstants(m_bindings.GetCapacity(SceneBindings::kInstancesSlot),
                                        isFirst || isSecond ? hzb : HzbView{}, isFirst);
    data.limits = {};
    data.limits.nodeCapacity = settings.maxNodes;
    data.limits.candidateCapacity = settings.maxCandidates;
    data.limits.visibleCapacity = settings.maxVisible;
    data.limits.deferredCapacity = settings.maxCandidates;
    data.limits.triangleCapacity = settings.maxTriangles;
    data.limits.options = (settings.isConeCulling ? ClusterCullingLimits::kOptionCone : 0u)
        | (isMeshShader ? ClusterCullingLimits::kOptionMeshShader : 0u);

    // The lists. The nodes have one for each level, and the one after the last level, which nothing enters.
    ClearedBuffers cleared;
    const auto createHeader = [&](const char* name) {
        const RdgBufferId id = graph.CreateBuffer(name, MakeBufferDesc(1, sizeof(WorkQueueHeader)));
        cleared.headers[cleared.headerCount++] = id;
        return id;
    };
    struct NodeQueue
    {
        RdgBufferId items = RdgBufferId::Invalid;
        RdgBufferId header = RdgBufferId::Invalid;
        std::uint32_t capacity = 0;
    };
    std::array<NodeQueue, kMaxNodeDepth> nodes;
    for (std::uint32_t level = 0; level < nodeDepth; ++level)
    {
        nodes[level].capacity = level + 1 < nodeDepth ? settings.maxNodes : 0;
        nodes[level].items =
            graph.CreateBuffer("Clusters.Nodes", MakeBufferDesc(nodes[level].capacity, sizeof(ClusterWorkItem)));
        nodes[level].header = createHeader("Clusters.NodesHeader");
    }
    const RdgBufferId candidates =
        graph.CreateBuffer("Clusters.Candidates", MakeBufferDesc(settings.maxCandidates, sizeof(ClusterWorkItem)));
    const RdgBufferId candidatesHeader = createHeader("Clusters.CandidatesHeader");
    const RdgBufferId visible =
        graph.CreateBuffer("Clusters.Unsorted", MakeBufferDesc(settings.maxVisible, sizeof(ClusterWorkItem)));
    const RdgBufferId visibleHeader = createHeader("Clusters.UnsortedHeader");
    if (isFirst)
    {
        lists.deferredClusters =
            graph.CreateBuffer("Clusters.Deferred", MakeBufferDesc(settings.maxCandidates, sizeof(ClusterWorkItem)));
        lists.deferredClustersHeader = createHeader("Clusters.DeferredHeader");
    }
    const RdgBufferId bucketCounts =
        graph.CreateBuffer("Clusters.BucketCounts", MakeBufferDesc(kBucketCount, sizeof(ClusterBucketCount)));
    lists.clusters =
        graph.CreateBuffer("Clusters.Visible", MakeBufferDesc(settings.maxVisible, sizeof(ClusterWorkItem)));
    lists.buckets = graph.CreateBuffer("Clusters.Buckets", MakeBufferDesc(kBucketCount, sizeof(glm::uvec2)));
    const std::size_t argumentsSize =
        isMeshShader ? sizeof(nvrhi::DispatchIndirectArguments) : sizeof(nvrhi::DrawIndexedIndirectArguments);
    lists.arguments = graph.CreateBuffer(
        "Clusters.Arguments",
        MakeBufferDesc(kBucketCount * static_cast<std::uint32_t>(argumentsSize / sizeof(std::uint32_t)),
                       sizeof(std::uint32_t)));
    cleared.bucketCounts = bucketCounts;
    cleared.arguments = lists.arguments;
    cleared.buckets = lists.buckets;

    rendercore::RdgPassBuilder clearPass = graph.AddPass("ClusterCulling.Clear", RdgPassKind::Copy);
    for (std::uint32_t i = 0; i < cleared.headerCount; ++i)
    {
        clearPass.Write(cleared.headers[i], RdgAccess::CopyWrite, RdgLoad::Discard);
    }
    clearPass.Write(cleared.bucketCounts, RdgAccess::CopyWrite, RdgLoad::Discard);
    clearPass.Write(cleared.arguments, RdgAccess::CopyWrite, RdgLoad::Discard);
    clearPass.Write(cleared.buckets, RdgAccess::CopyWrite, RdgLoad::Discard);
    clearPass.Execute([cleared](const RdgPassContext& context) { Record(cleared, context); });

    // The shaders always count: without somebody who wants it, in a buffer whose contents do not matter.
    const bool isCounting = counters != RdgBufferId::Invalid;
    const RdgBufferId usedCounters =
        isCounting ? counters : graph.CreateBuffer("Clusters.UnusedCounters", MakeBufferDesc(1, sizeof(CullingCounters)));
    bool isCountersWritten = isCounting;
    const auto writeCounters = [&](rendercore::RdgPassBuilder& pass) {
        pass.Write(usedCounters, RdgAccess::Uav, isCountersWritten ? RdgLoad::Keep : RdgLoad::Discard);
        isCountersWritten = true;
    };
    const auto readQueue = [&](rendercore::RdgPassBuilder& pass, RdgBufferId items, RdgBufferId header) {
        pass.Read(items, RdgAccess::NonPixelShaderRead);
        pass.Read(header, RdgAccess::NonPixelShaderRead);
        pass.Read(header, RdgAccess::IndirectRead);
    };

    // 1. Traversal.
    static constexpr std::array<const char*, kMaxNodeDepth> kLevelNames = {
        "ClusterTraversal.0", "ClusterTraversal.1", "ClusterTraversal.2", "ClusterTraversal.3",
        "ClusterTraversal.4", "ClusterTraversal.5", "ClusterTraversal.6", "ClusterTraversal.7"};
    for (std::uint32_t level = 0; level < nodeDepth; ++level)
    {
        // The capacity of the instances is the one of WorkQueueHeader or less: InstanceCulling never writes beyond.
        const NodeQueue input = level == 0 ? NodeQueue{instances.clusterInstances, instances.clusterInstancesHeader,
                                                       WorkQueueHeader::kMaxCapacity}
                                           : nodes[level - 1];
        const NodeQueue output = nodes[level];
        rendercore::RdgPassBuilder pass = graph.AddPass(kLevelNames[level], RdgPassKind::Compute);
        sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
        readQueue(pass, input.items, input.header);
        pass.Write(output.items, RdgAccess::Uav, RdgLoad::Discard);
        pass.Write(output.header, RdgAccess::Uav, RdgLoad::Keep);
        pass.Write(candidates, RdgAccess::Uav, level == 0 ? RdgLoad::Discard : RdgLoad::Keep);
        pass.Write(candidatesHeader, RdgAccess::Uav, RdgLoad::Keep);
        writeCounters(pass);
        pass.Execute([this, viewIndex, input, output, candidates, candidatesHeader, usedCounters,
                      isRoot = level == 0](const RdgPassContext& context) {
            nvrhi::IBuffer& inputHeader = context.GetBuffer(input.header);
            nvrhi::IBuffer& inputItems = context.GetBuffer(input.items);
            nvrhi::BindingSetDesc desc;
            desc.addItem(SetItem::ConstantBuffer(kConstantsSlot, m_constantsBuffer))
                .addItem(SetItem::StructuredBuffer_SRV(kInputSlot, &inputItems))
                .addItem(SetItem::StructuredBuffer_SRV(kInputHeaderSlot, &inputHeader))
                .addItem(SetItem::StructuredBuffer_UAV(kNodesSlot, &context.GetBuffer(output.items)))
                .addItem(SetItem::StructuredBuffer_UAV(kNodesHeaderSlot, &context.GetBuffer(output.header)))
                .addItem(SetItem::StructuredBuffer_UAV(kCandidatesSlot, &context.GetBuffer(candidates)))
                .addItem(SetItem::StructuredBuffer_UAV(kCandidatesHeaderSlot, &context.GetBuffer(candidatesHeader)))
                .addItem(SetItem::StructuredBuffer_UAV(kTraversalCountersSlot, &context.GetBuffer(usedCounters)))
                .addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(ClusterCullingLimits)));
            ViewData viewData = m_views[viewIndex];
            viewData.limits.nodeCapacity = output.capacity;
            const auto inputCount =
                static_cast<std::uint32_t>(inputItems.getDesc().byteSize / inputItems.getDesc().structStride);
            context.GetCommandList().writeBuffer(m_constantsBuffer, &viewData.constants, sizeof(viewData.constants));
            if (SetState(context, isRoot ? m_rootPipeline : m_nodePipeline,
                         m_context.bindingSets.Get(desc, *m_traversalLayout), &inputHeader, viewData,
                         std::min(input.capacity, inputCount)))
            {
                context.GetCommandList().dispatchIndirect(0);
            }
        });
    }

    // 2. Clusters: the candidates and, in the second phase, also what the first one deferred.
    const auto addClusterPass = [&](const char* name, RdgBufferId items, RdgBufferId header, bool isRetest) {
        rendercore::RdgPassBuilder pass = graph.AddPass(name, RdgPassKind::Compute);
        sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
        readQueue(pass, items, header);
        pass.Write(visible, RdgAccess::Uav, isRetest ? RdgLoad::Keep : RdgLoad::Discard);
        pass.Write(visibleHeader, RdgAccess::Uav, RdgLoad::Keep);
        pass.Write(bucketCounts, RdgAccess::Uav, RdgLoad::Keep);
        writeCounters(pass);
        if (isFirst || isSecond)
        {
            pass.Read(hzb.texture, RdgAccess::NonPixelShaderRead);
        }
        if (isFirst)
        {
            pass.Write(lists.deferredClusters, RdgAccess::Uav, RdgLoad::Discard);
            pass.Write(lists.deferredClustersHeader, RdgAccess::Uav, RdgLoad::Keep);
        }
        pass.Execute([this, viewIndex, items, header, visible, visibleHeader, bucketCounts, usedCounters,
                      hzbTexture = hzb.texture, deferred = lists.deferredClusters,
                      deferredHeader = lists.deferredClustersHeader, isFirst, isSecond,
                      isRetest](const RdgPassContext& context) {
            nvrhi::IBuffer& inputHeader = context.GetBuffer(header);
            nvrhi::BindingSetDesc desc;
            desc.addItem(SetItem::ConstantBuffer(kConstantsSlot, m_constantsBuffer))
                .addItem(SetItem::StructuredBuffer_SRV(kInputSlot, &context.GetBuffer(items)))
                .addItem(SetItem::StructuredBuffer_SRV(kInputHeaderSlot, &inputHeader))
                .addItem(SetItem::StructuredBuffer_UAV(kVisibleSlot, &context.GetBuffer(visible)))
                .addItem(SetItem::StructuredBuffer_UAV(kVisibleHeaderSlot, &context.GetBuffer(visibleHeader)))
                .addItem(SetItem::StructuredBuffer_UAV(kBucketCountsSlot, &context.GetBuffer(bucketCounts)))
                .addItem(SetItem::StructuredBuffer_UAV(kCountersSlot, &context.GetBuffer(usedCounters)));
            if (isFirst || isSecond)
            {
                desc.addItem(SetItem::Texture_SRV(kHzbSlot, &context.GetTexture(hzbTexture)));
            }
            if (isFirst)
            {
                desc.addItem(SetItem::StructuredBuffer_UAV(kDeferredSlot, &context.GetBuffer(deferred)))
                    .addItem(SetItem::StructuredBuffer_UAV(kDeferredHeaderSlot, &context.GetBuffer(deferredHeader)));
            }
            desc.addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(ClusterCullingLimits)));
            nvrhi::IBindingLayout& layout =
                isFirst ? *m_firstClusterLayout : isSecond ? *m_secondClusterLayout : *m_clusterLayout;
            const ViewData& viewData = m_views[viewIndex];
            context.GetCommandList().writeBuffer(m_constantsBuffer, &viewData.constants, sizeof(viewData.constants));
            if (SetState(context,
                         isFirst      ? m_firstClusterPipeline
                             : isSecond ? m_secondClusterPipeline
                                        : m_clusterPipeline,
                         m_context.bindingSets.Get(desc, layout), &inputHeader, viewData,
                         viewData.limits.candidateCapacity,
                         isRetest))
            {
                context.GetCommandList().dispatchIndirect(0);
            }
        });
    };
    addClusterPass(isSecond ? "ClusterCulling.Second" : "ClusterCulling", candidates, candidatesHeader, false);
    if (isSecond && first->deferredClusters != RdgBufferId::Invalid)
    {
        addClusterPass("ClusterCulling.Deferred", first->deferredClusters, first->deferredClustersHeader, true);
    }

    // 3. Buckets.
    rendercore::RdgPassBuilder bucketPass = graph.AddPass("ClusterCulling.Buckets", RdgPassKind::Compute);
    sceneBuffers.DeclareReads(bucketPass, RdgAccess::NonPixelShaderRead);
    readQueue(bucketPass, visible, visibleHeader);
    bucketPass.Write(bucketCounts, RdgAccess::Uav, RdgLoad::Keep);
    bucketPass.Write(lists.buckets, RdgAccess::Uav, RdgLoad::Keep);
    bucketPass.Write(lists.arguments, RdgAccess::Uav, RdgLoad::Keep);
    bucketPass.Write(lists.clusters, RdgAccess::Uav, RdgLoad::Discard);
    bucketPass.Execute([this, viewIndex, visible, visibleHeader, bucketCounts, buckets = lists.buckets,
                        arguments = lists.arguments, sorted = lists.clusters](const RdgPassContext& context) {
        nvrhi::IBuffer& header = context.GetBuffer(visibleHeader);
        nvrhi::IBuffer& places = context.GetBuffer(bucketCounts);
        nvrhi::BindingSetDesc desc;
        desc.addItem(SetItem::StructuredBuffer_SRV(kUnsortedSlot, &context.GetBuffer(visible)))
            .addItem(SetItem::StructuredBuffer_SRV(kUnsortedHeaderSlot, &header))
            .addItem(SetItem::StructuredBuffer_UAV(kPlacesSlot, &places))
            .addItem(SetItem::StructuredBuffer_UAV(kBucketsSlot, &context.GetBuffer(buckets)))
            .addItem(SetItem::StructuredBuffer_UAV(kArgumentsSlot, &context.GetBuffer(arguments)))
            .addItem(SetItem::StructuredBuffer_UAV(kSortedSlot, &context.GetBuffer(sorted)))
            .addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(ClusterCullingLimits)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_bucketLayout);
        const ViewData& viewData = m_views[viewIndex];
        nvrhi::ICommandList& commandList = context.GetCommandList();
        if (!SetState(context, m_bucketPipeline, set, nullptr, viewData, viewData.limits.visibleCapacity))
        {
            return;
        }
        commandList.dispatch(1);
        // The second dispatch takes the places that the first one left.
        commandList.setBufferState(&places, nvrhi::ResourceStates::UnorderedAccess);
        commandList.commitBarriers();
        if (SetState(context, m_scatterPipeline, set, &header, viewData, viewData.limits.visibleCapacity))
        {
            commandList.dispatchIndirect(0);
        }
    });

    // 4. Triangles.
    if (!isMeshShader)
    {
        lists.indices = graph.CreateBuffer("Clusters.Indices",
                                           MakeBufferDesc(settings.maxTriangles * 3, sizeof(std::uint32_t)));
        rendercore::RdgPassBuilder pass = graph.AddPass("ClusterCulling.Triangles", RdgPassKind::Compute);
        sceneBuffers.DeclareReads(pass, RdgAccess::NonPixelShaderRead);
        readQueue(pass, lists.clusters, visibleHeader);
        pass.Read(lists.arguments, RdgAccess::NonPixelShaderRead);
        pass.Write(bucketCounts, RdgAccess::Uav, RdgLoad::Keep);
        pass.Write(lists.indices, RdgAccess::Uav, RdgLoad::Discard);
        writeCounters(pass);
        pass.Execute([this, viewIndex, clusters = lists.clusters, visibleHeader, arguments = lists.arguments,
                      bucketCounts, indices = lists.indices, usedCounters](const RdgPassContext& context) {
            nvrhi::IBuffer& header = context.GetBuffer(visibleHeader);
            nvrhi::BindingSetDesc desc;
            desc.addItem(SetItem::StructuredBuffer_SRV(kTriangleClustersSlot, &context.GetBuffer(clusters)))
                .addItem(SetItem::StructuredBuffer_SRV(kTriangleHeaderSlot, &header))
                .addItem(SetItem::StructuredBuffer_SRV(kTriangleArgumentsSlot, &context.GetBuffer(arguments)))
                .addItem(SetItem::StructuredBuffer_UAV(kTrianglePlacesSlot, &context.GetBuffer(bucketCounts)))
                .addItem(SetItem::StructuredBuffer_UAV(kTriangleIndicesSlot, &context.GetBuffer(indices)))
                .addItem(SetItem::StructuredBuffer_UAV(kTriangleCountersSlot, &context.GetBuffer(usedCounters)))
                .addItem(SetItem::PushConstants(kPushConstantsSlot, sizeof(ClusterCullingLimits)));
            const ViewData& viewData = m_views[viewIndex];
            if (SetState(context, m_trianglePipeline, m_context.bindingSets.Get(desc, *m_triangleLayout), &header,
                         viewData,
                         viewData.limits.visibleCapacity))
            {
                context.GetCommandList().dispatchIndirect(0);
            }
        });
    }
    return lists;
}

} // namespace reality::renderer
