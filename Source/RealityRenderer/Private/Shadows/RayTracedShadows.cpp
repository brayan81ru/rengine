#include "Shadows/RayTracedShadows.h"

#include "Deferred/GBuffer.h"
#include "GpuScene/SceneBindings.h"
#include "GpuScene/SceneBufferIds.h"
#include "RayTracing/RayTracingView.h"
#include "RendererContext.h"
#include "Resources/BindingLayoutCache.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/RayShadowConstants.h"
#include "Shadows/RayShadowSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <ShaderLayouts/RayTracing/Shadows/Trace.h>

#include <cmath>
#include <initializer_list>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::RayTracing::Shadows::Trace::RayShadowConstants::Matches<RayShadowConstants>());

constexpr std::uint32_t kGroupSize = 8; // GROUP_SIZE of the shaders.
constexpr std::uint32_t kSequenceLength = 64; // Points of the disc before they repeat.
constexpr std::uint32_t kFilterIterations = 2;
constexpr std::uint32_t kPushConstantsSlot = 15; // Of the passes without SceneBindings.
constexpr std::uint32_t kTracePushConstantsSlot = RayTracingView::kFirstPassSlot + 3;
// cos(1 degree). A light that turns more in a frame is another one, or its time has jumped.
constexpr float kLightJumpCosine = 0.99985f;
constexpr nvrhi::Format kShadowFormat = nvrhi::Format::RG16_FLOAT;
constexpr nvrhi::Format kTileFormat = nvrhi::Format::RGBA16_FLOAT;
constexpr nvrhi::Format kDistanceFormat = nvrhi::Format::R32_FLOAT;

constexpr std::uint32_t GetGroupCount(std::uint32_t size) noexcept
{
    return (size + kGroupSize - 1) / kGroupSize;
}

// The bindings of a pass without SceneBindings: in order from 0, an optional view, textures that are read and textures
// that are written; and the push constants.
struct Bindings
{
    nvrhi::IBuffer* view = nullptr;
    std::initializer_list<nvrhi::ITexture*> reads;
    std::initializer_list<nvrhi::ITexture*> writes;
};

void Dispatch(const RendererContext& context, nvrhi::ICommandList& commands, nvrhi::IBindingLayout& layout,
              const OnDemandComputePipeline& usedPipeline, const Bindings& bindings, const RayShadowConstants& constants,
              std::uint32_t groupsX, std::uint32_t groupsY)
{
    nvrhi::BindingSetDesc desc;
    std::uint32_t slot = 0;
    if (bindings.view != nullptr)
    {
        desc.addItem(nvrhi::BindingSetItem::ConstantBuffer(slot++, bindings.view));
    }
    for (nvrhi::ITexture* const texture : bindings.reads)
    {
        desc.addItem(nvrhi::BindingSetItem::Texture_SRV(slot++, texture));
    }
    for (nvrhi::ITexture* const texture : bindings.writes)
    {
        desc.addItem(nvrhi::BindingSetItem::Texture_UAV(slot++, texture));
    }
    desc.addItem(nvrhi::BindingSetItem::PushConstants(kPushConstantsSlot, sizeof(constants)));
    nvrhi::IBindingSet* const set = context.bindingSets.Get(desc, layout);
    nvrhi::IComputePipeline* const pipeline = usedPipeline.Get(context.pipelines);
    if (set == nullptr || pipeline == nullptr)
    {
        return;
    }
    nvrhi::ComputeState state;
    state.pipeline = pipeline;
    state.bindings.push_back(set);
    commands.setComputeState(state);
    commands.setPushConstants(&constants, sizeof(constants));
    commands.dispatch(groupsX, groupsY);
}

} // namespace

RayTracedShadows::RayTracedShadows(const RendererContext& context, const SceneBindings& bindings,
                                   nvrhi::IBuffer& view) noexcept
    : m_context(context)
    , m_bindings(bindings)
    , m_viewBuffer(&view)
{
}

std::unique_ptr<RayTracedShadows> RayTracedShadows::Create(const RendererContext& context,
                                                           const SceneBindings& bindings, nvrhi::IBuffer& view)
{
    REALITY_ASSERT(context.isRayTracing);
    std::unique_ptr<RayTracedShadows> shadows(new RayTracedShadows(context, bindings, view));
    return shadows->CreateLayouts() ? std::move(shadows) : nullptr;
}

bool RayTracedShadows::CreateLayouts()
{
    using Item = nvrhi::BindingLayoutItem;
    nvrhi::BindingLayoutDesc trace;
    trace.visibility = nvrhi::ShaderType::Compute;
    trace.addItem(Item::RayTracingAccelStruct(RayTracingView::kTlasSlot))
        .addItem(Item::StructuredBuffer_SRV(RayTracingView::kIndicesSlot))
        .addItem(Item::Texture_SRV(RayTracingView::kFirstPassSlot))
        .addItem(Item::Texture_SRV(RayTracingView::kFirstPassSlot + 1))
        .addItem(Item::Texture_UAV(RayTracingView::kFirstPassSlot + 2))
        .addItem(Item::PushConstants(kTracePushConstantsSlot, sizeof(RayShadowConstants)));
    m_layouts[kTrace] = BindingLayoutCache::GetOrCreate(m_context, trace);

    const auto makeLayout = [this](bool hasView, std::uint32_t reads, std::uint32_t writes) {
        nvrhi::BindingLayoutDesc desc;
        desc.visibility = nvrhi::ShaderType::Compute;
        std::uint32_t slot = 0;
        if (hasView)
        {
            desc.addItem(Item::VolatileConstantBuffer(slot++));
        }
        for (std::uint32_t i = 0; i < reads; ++i)
        {
            desc.addItem(Item::Texture_SRV(slot++));
        }
        for (std::uint32_t i = 0; i < writes; ++i)
        {
            desc.addItem(Item::Texture_UAV(slot++));
        }
        desc.addItem(Item::PushConstants(kPushConstantsSlot, sizeof(RayShadowConstants)));
        return BindingLayoutCache::GetOrCreate(m_context, desc);
    };
    m_layouts[kClassify] = makeLayout(false, 3, 1);
    m_layouts[kDilateTiles] = makeLayout(false, 1, 1);
    m_layouts[kFilter] = makeLayout(true, 4, 1);
    m_layouts[kAccumulate] = makeLayout(true, 6, 2);

    constexpr std::array<const char*, kPassCount> shaders{
        "RayTracing/Shadows/Trace", "RayTracing/Shadows/Classify", "RayTracing/Shadows/DilateTiles",
        "RayTracing/Shadows/Filter", "RayTracing/Shadows/Accumulate"};
    for (std::uint32_t pass = 0; pass < kPassCount; ++pass)
    {
        if (!m_layouts[pass])
        {
            return false;
        }
        rendercore::ComputePipelineRequest request;
        request.shader = {shaders[pass], "mainCS", nvrhi::ShaderType::Compute, {}};
        if (pass == kTrace)
        {
            m_context.tables.AddLayouts(request.bindingLayouts);
            request.bindingLayouts.push_back(m_bindings.GetLayout());
        }
        request.bindingLayouts.push_back(m_layouts[pass]);
        m_pipelines[pass].SetRequest(std::move(request));
    }
    return true;
}

bool RayTracedShadows::PreparePipelines()
{
    bool isReady = true;
    for (OnDemandComputePipeline& pipeline : m_pipelines)
    {
        isReady = pipeline.Prepare(m_context.pipelines) && isReady; // All of them are requested at once.
    }
    return isReady;
}

bool RayTracedShadows::Prepare(rhi::Extent2D extent)
{
    if (!PreparePipelines())
    {
        return false;
    }
    if (extent == m_extent && m_history[0])
    {
        return true;
    }
    m_hasHistory = false;
    const auto create = [&](const char* name, nvrhi::Format format) {
        nvrhi::TextureDesc desc;
        desc.width = extent.width;
        desc.height = extent.height;
        desc.format = format;
        desc.isUAV = true;
        desc.debugName = name;
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        return GpuFactory::CreateTexture(m_context.device, desc);
    };
    m_history = {create("RayShadowHistory0", kShadowFormat), create("RayShadowHistory1", kShadowFormat)};
    m_distances = {create("RayShadowDistance0", kDistanceFormat), create("RayShadowDistance1", kDistanceFormat)};
    m_extent = extent;
    const bool isCreated = m_history[0] && m_history[1] && m_distances[0] && m_distances[1];
    if (!isCreated)
    {
        m_history = {};
    }
    return isCreated;
}

rendercore::RdgTextureId RayTracedShadows::AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                                     const SceneBufferIds& sceneBuffers,
                                                     const RayTracingView& rayTracing, const RelativeCamera& camera,
                                                     const DirectionalLightProxy& light,
                                                     const RayShadowSettings& settings, float nearPlane)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;
    using rendercore::RdgPassContext;
    using rendercore::RdgTextureId;
    REALITY_ASSERT(rayTracing.IsValid());
    const rhi::Extent2D extent = gbuffer.extent;
    REALITY_ASSERT_MSG(extent == m_extent && m_history[0], "Prepare comes first");

    RayShadowConstants constants;
    constants.toLight = -glm::normalize(light.direction);
    constants.tanAngularRadius = std::tan(light.angularRadius);
    constants.receiverError = rayTracing.receiverError;
    constants.coneSpread = 2.0f / (std::abs(camera.projection[1][1]) * static_cast<float>(extent.height));
    constants.maxFilterRadius = settings.maxFilterRadius;
    constants.maxHistory = static_cast<float>(settings.maxHistory);
    constants.clampScale = settings.historyClamp;
    constants.frame = m_frame % kSequenceLength;
    constants.nearPlane = nearPlane;
    if (glm::dot(constants.toLight, m_toLight) < kLightJumpCosine)
    {
        m_hasHistory = false;
    }
    m_toLight = constants.toLight;
    constants.hasHistory = m_hasHistory ? 1u : 0u;

    const std::uint32_t now = m_frame % 2;
    const RdgTextureId history = graph.ImportTexture("RayShadow.History", *m_history[now]);
    const RdgTextureId previousHistory = graph.ImportTexture("RayShadow.PreviousHistory", *m_history[1 - now]);
    const RdgTextureId distance = graph.ImportTexture("RayShadow.Distance", *m_distances[now]);
    const RdgTextureId previousDistance = graph.ImportTexture("RayShadow.PreviousDistance", *m_distances[1 - now]);
    ++m_frame;
    m_hasHistory = true;

    const auto createTexture = [&](const char* name, nvrhi::Format format, std::uint32_t width, std::uint32_t height) {
        rendercore::RdgTextureDesc desc;
        desc.width = width;
        desc.height = height;
        desc.format = format;
        return graph.CreateTexture(name, desc);
    };
    const std::uint32_t groupsX = GetGroupCount(extent.width);
    const std::uint32_t groupsY = GetGroupCount(extent.height);
    const RdgTextureId traced = createTexture("RayShadow.Trace", kShadowFormat, extent.width, extent.height);
    const RdgTextureId ownTiles = createTexture("RayShadow.OwnTiles", kTileFormat, groupsX, groupsY);
    const RdgTextureId tiles = createTexture("RayShadow.Tiles", kTileFormat, groupsX, groupsY);
    const std::array<RdgTextureId, kFilterIterations> filtered{
        createTexture("RayShadow.Filtered0", kShadowFormat, extent.width, extent.height),
        createTexture("RayShadow.Filtered1", kShadowFormat, extent.width, extent.height)};

    rendercore::RdgPassBuilder tracePass = graph.AddPass("RayShadow.Trace", rendercore::RdgPassKind::Compute);
    sceneBuffers.DeclareReads(tracePass, RdgAccess::NonPixelShaderRead);
    tracePass.Read(rayTracing.tlas);
    tracePass.Read(gbuffer.depth, RdgAccess::NonPixelShaderRead)
        .Read(gbuffer.normal, RdgAccess::NonPixelShaderRead)
        .Write(traced, RdgAccess::Uav, RdgLoad::Discard);
    tracePass.Execute([this, constants, rayTracing, traced, depth = gbuffer.depth, normal = gbuffer.normal, groupsX,
                       groupsY](const RdgPassContext& context) {
        using SetItem = nvrhi::BindingSetItem;
        nvrhi::BindingSetDesc desc;
        desc.addItem(SetItem::RayTracingAccelStruct(RayTracingView::kTlasSlot,
                                                    &context.GetAccelStruct(rayTracing.tlas)))
            .addItem(SetItem::StructuredBuffer_SRV(RayTracingView::kIndicesSlot, rayTracing.indices))
            .addItem(SetItem::Texture_SRV(RayTracingView::kFirstPassSlot, &context.GetTexture(depth)))
            .addItem(SetItem::Texture_SRV(RayTracingView::kFirstPassSlot + 1, &context.GetTexture(normal)))
            .addItem(SetItem::Texture_UAV(RayTracingView::kFirstPassSlot + 2, &context.GetTexture(traced)))
            .addItem(SetItem::PushConstants(kTracePushConstantsSlot, sizeof(constants)));
        nvrhi::IBindingSet* const set = m_context.bindingSets.Get(desc, *m_layouts[kTrace]);
        nvrhi::IComputePipeline* const pipeline = m_pipelines[kTrace].Get(m_context.pipelines);
        if (set == nullptr || pipeline == nullptr || m_bindings.Get() == nullptr)
        {
            return;
        }
        nvrhi::ComputeState state;
        state.pipeline = pipeline;
        m_context.tables.AddSets(state.bindings);
        state.bindings.push_back(m_bindings.Get());
        state.bindings.push_back(set);
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.setComputeState(state);
        commands.setPushConstants(&constants, sizeof(constants));
        commands.dispatch(groupsX, groupsY);
    });

    rendercore::RdgPassBuilder classifyPass = graph.AddPass("RayShadow.Classify", rendercore::RdgPassKind::Compute);
    classifyPass.Read(traced, RdgAccess::NonPixelShaderRead)
        .Read(gbuffer.depth, RdgAccess::NonPixelShaderRead)
        .Read(gbuffer.normal, RdgAccess::NonPixelShaderRead)
        .Write(ownTiles, RdgAccess::Uav, RdgLoad::Discard);
    classifyPass.Execute([this, constants, traced, ownTiles, depth = gbuffer.depth, normal = gbuffer.normal, groupsX,
                          groupsY](const RdgPassContext& context) {
        Dispatch(m_context, context.GetCommandList(), *m_layouts[kClassify], m_pipelines[kClassify],
                 {nullptr,
                  {&context.GetTexture(traced), &context.GetTexture(depth), &context.GetTexture(normal)},
                  {&context.GetTexture(ownTiles)}},
                 constants, groupsX, groupsY);
    });

    rendercore::RdgPassBuilder dilatePass = graph.AddPass("RayShadow.DilateTiles", rendercore::RdgPassKind::Compute);
    dilatePass.Read(ownTiles, RdgAccess::NonPixelShaderRead).Write(tiles, RdgAccess::Uav, RdgLoad::Discard);
    dilatePass.Execute([this, constants, ownTiles, tiles, groupsX, groupsY](const RdgPassContext& context) {
        Dispatch(m_context, context.GetCommandList(), *m_layouts[kDilateTiles], m_pipelines[kDilateTiles],
                 {nullptr, {&context.GetTexture(ownTiles)}, {&context.GetTexture(tiles)}}, constants,
                 GetGroupCount(groupsX), GetGroupCount(groupsY));
    });

    RdgTextureId input = traced;
    for (std::uint32_t i = 0; i < kFilterIterations; ++i)
    {
        rendercore::RdgPassBuilder filterPass = graph.AddPass("RayShadow.Filter", rendercore::RdgPassKind::Compute);
        filterPass.Read(input, RdgAccess::NonPixelShaderRead)
            .Read(tiles, RdgAccess::NonPixelShaderRead)
            .Read(gbuffer.depth, RdgAccess::NonPixelShaderRead)
            .Read(gbuffer.normal, RdgAccess::NonPixelShaderRead)
            .Write(filtered[i], RdgAccess::Uav, RdgLoad::Discard);
        RayShadowConstants iteration = constants;
        iteration.iteration = i;
        filterPass.Execute([this, iteration, input, output = filtered[i], tiles, depth = gbuffer.depth,
                            normal = gbuffer.normal, groupsX, groupsY](const RdgPassContext& context) {
            Dispatch(m_context, context.GetCommandList(), *m_layouts[kFilter], m_pipelines[kFilter],
                     {m_viewBuffer.Get(),
                      {&context.GetTexture(input), &context.GetTexture(tiles), &context.GetTexture(depth),
                       &context.GetTexture(normal)},
                      {&context.GetTexture(output)}},
                     iteration, groupsX, groupsY);
        });
        input = filtered[i];
    }

    rendercore::RdgPassBuilder mixPass = graph.AddPass("RayShadow.Accumulate", rendercore::RdgPassKind::Compute);
    for (const RdgTextureId read : {input, tiles, gbuffer.depth, gbuffer.velocity, previousHistory, previousDistance})
    {
        mixPass.Read(read, RdgAccess::NonPixelShaderRead);
    }
    mixPass.Write(history, RdgAccess::Uav, RdgLoad::Discard).Write(distance, RdgAccess::Uav, RdgLoad::Discard);
    mixPass.Execute([this, constants, input, tiles, depth = gbuffer.depth, velocity = gbuffer.velocity,
                     previousHistory, previousDistance, history, distance, groupsX,
                     groupsY](const RdgPassContext& context) {
        Dispatch(m_context, context.GetCommandList(), *m_layouts[kAccumulate], m_pipelines[kAccumulate],
                 {m_viewBuffer.Get(),
                  {&context.GetTexture(input), &context.GetTexture(tiles), &context.GetTexture(depth),
                   &context.GetTexture(velocity), &context.GetTexture(previousHistory),
                   &context.GetTexture(previousDistance)},
                  {&context.GetTexture(history), &context.GetTexture(distance)}},
                 constants, groupsX, groupsY);
    });
    return history;
}

} // namespace reality::renderer
