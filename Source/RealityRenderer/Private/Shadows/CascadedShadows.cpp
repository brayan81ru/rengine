#include "Shadows/CascadedShadows.h"

#include "Culling/CullingPhase.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Culling/InstanceCulling.h"
#include "Deferred/SceneDrawLists.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "GpuScene/SceneBufferIds.h"
#include "Hzb/HzbView.h"
#include "Material/MaterialPrograms.h"
#include "Meshlets/ClusterCulling.h"
#include "Meshlets/MeshletSettings.h"
#include "RendererContext.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/GpuInstanceData.h"
#include "Shadows/CascadeLayout.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/CascadedShadowsInputs.h"
#include "Shadows/LightBasis.h"
#include "Shadows/ShadowBiasSettings.h"
#include "Shadows/ShadowDepthPass.h"
#include "Shadows/ShadowDepthTarget.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/MeshInstance.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <ShaderLayouts/Shadows/ShadowMask.h>

#include <nvrhi/utils.h>

#include <cmath>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Shadows::ShadowMask::ShadowConstants::Matches<ShadowConstants>());
static_assert(ShadowConstants::kMaxCascades == CascadeSettings::kMaxCount);
static_assert(ShadowConstants::kMaxSearchSamples == ShadowFilterSettings::kMaxSearchSamples);
static_assert(ShadowConstants::kMaxFilterSamples == ShadowFilterSettings::kMaxFilterSamples);
static_assert(ShadowDepthPass::kMaxPassesPerFrame >= 2 * CascadeSettings::kMaxCount);

nvrhi::TextureSubresourceSet GetSlice(std::uint32_t slice) noexcept
{
    return {0, 1, slice, 1};
}

// Of what moves and casts a shadow, relative to the camera.
void FindMovableBounds(const RelativeScene& relative, const GpuScene& scene, std::vector<core::Aabb>& bounds)
{
    bounds.clear();
    const std::span<const std::uint32_t> slots = scene.GetProxySlots();
    const std::span<const GpuInstanceData> instances = scene.GetInstances();
    for (const MeshInstance& mesh : relative.GetMeshes())
    {
        const std::uint32_t slot = slots[mesh.proxyIndex];
        if (slot != GpuScene::kNoSlot && (instances[slot].flags & GpuInstanceData::kFlagMovableCaster) != 0)
        {
            bounds.push_back(mesh.bounds);
        }
    }
}

// Everything but the cascades.
ShadowConstants MakeConstants(const LightBasis& basis, const CascadeSettings& settings, float angularRadius)
{
    const ShadowFilterSettings filter = ShadowFilterSettings::FromCVars();
    const ShadowBiasSettings bias = ShadowBiasSettings::FromCVars();
    ShadowConstants constants;
    constants.right = glm::vec3(basis.right);
    constants.up = glm::vec3(basis.up);
    constants.toLight = glm::vec3(basis.toLight);
    constants.tanAngularRadius = std::tan(angularRadius);
    constants.resolution = static_cast<float>(settings.resolution);
    constants.cascadeCount = settings.count;
    constants.filter = static_cast<std::uint32_t>(filter.filter);
    constants.transition = settings.transition;
    constants.grazingCosine = bias.grazingCosine;
    constants.depthBias = bias.depth;
    constants.slopeBias = bias.slope;
    constants.normalBias = bias.normal;
    constants.maxSlope = bias.maxSlope;
    return constants;
}

} // namespace

CascadedShadows::CascadedShadows(const RendererContext& context, InstanceCulling& instanceCulling,
                                 ClusterCulling& clusterCulling, ShadowDepthPass& depthPass) noexcept
    : m_context(context)
    , m_instanceCulling(instanceCulling)
    , m_clusterCulling(clusterCulling)
    , m_depthPass(depthPass)
    , m_maps(context)
{
}

std::unique_ptr<CascadedShadows> CascadedShadows::Create(const RendererContext& context,
                                                         InstanceCulling& instanceCulling,
                                                         ClusterCulling& clusterCulling, ShadowDepthPass& depthPass)
{
    std::unique_ptr<CascadedShadows> shadows(
        new CascadedShadows(context, instanceCulling, clusterCulling, depthPass));
    nvrhi::TextureDesc desc;
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.format = ShadowMaps::kFormat;
    desc.isRenderTarget = true;
    desc.debugName = "No shadow maps";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    shadows->m_noMaps = GpuFactory::CreateTexture(context.device, desc);
    shadows->m_constantsBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(ShadowConstants)), "Shadows",
                                                       rhi::FramesInFlight::kMaxCount + 1));
    return shadows->m_noMaps && shadows->m_constantsBuffer ? std::move(shadows) : nullptr;
}

std::optional<std::size_t> CascadedShadows::FindLight(std::span<const DirectionalLightProxy> lights) noexcept
{
    std::optional<std::size_t> brightest;
    for (std::size_t i = 0; i < lights.size(); ++i)
    {
        if (lights[i].isCastingShadows && lights[i].illuminance > 0.0f
            && (!brightest || lights[i].illuminance > lights[*brightest].illuminance))
        {
            brightest = i;
        }
    }
    return brightest;
}

ShadowView CascadedShadows::AddPasses(rendercore::RenderGraph& graph, const CascadedShadowsInputs& inputs)
{
    m_stats = {};
    m_constants = {};
    const CascadeSettings settings = CascadeSettings::FromCVars(m_context.device.GetCaps().maxTextureSize2D);
    const bool isEnabled = settings.isEnabled && inputs.light != nullptr;
    // Without shadows there is no memory for them either.
    const ShadowMaps::UpdateResult result = m_maps.Update(settings.resolution, isEnabled ? settings.count : 0);
    const bool hasShadows = isEnabled && result != ShadowMaps::UpdateResult::Failed;
    ShadowView view;
    view.constants = m_constantsBuffer;
    view.hasShadows = hasShadows;
    if (hasShadows)
    {
        view.maps = m_maps.Import(graph);
        // The level of detail of what is kept.
        const std::int32_t forcedLod = inputs.culling.forcedLod;
        if (result == ShadowMaps::UpdateResult::Created || forcedLod != m_forcedLod)
        {
            m_cache.Invalidate();
        }
        m_forcedLod = forcedLod;
        AddCascades(graph, inputs, settings, view.maps);
    }
    else
    {
        m_cache.Invalidate();
        view.maps = graph.ImportTexture("NoShadowMaps", *m_noMaps);
    }

    rendercore::RdgPassBuilder pass = graph.AddPass("UploadShadows", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    pass.Execute([this](const rendercore::RdgPassContext& context) {
        context.GetCommandList().writeBuffer(m_constantsBuffer, &m_constants, sizeof(m_constants));
    });
    return view;
}

void CascadedShadows::AddCascades(rendercore::RenderGraph& graph, const CascadedShadowsInputs& inputs,
                                  const CascadeSettings& settings, rendercore::RdgTextureId maps)
{
    const glm::dvec3& camera = inputs.relative.GetCamera().origin;
    const LightBasis basis = LightBasis::FromDirection(inputs.light->direction);
    const CascadeLayout::Shapes shapes =
        CascadeLayout::MakeShapes(settings, ShadowFilterSettings::FromCVars().maxRadius);
    FindMovableBounds(inputs.relative, inputs.gpuScene, m_movableBounds);
    const std::span<const CascadeWork> work =
        m_cache.Update(settings, basis, shapes, camera, inputs.staticChanges, m_movableBounds);
    m_constants = MakeConstants(basis, settings, inputs.light->angularRadius);
    m_constants.receiverError = inputs.receiverError;

    MeshletSettings meshlets = inputs.meshlets;
    meshlets.isConeCulling = false; // Both faces are drawn.
    for (std::uint32_t i = 0; i < work.size(); ++i)
    {
        const CascadeWork& cascade = work[i];
        const std::uint32_t staticSlice = m_maps.GetStaticSlice(i);
        const std::uint32_t slice = cascade.isDrawingMovable ? m_maps.GetComposedSlice(i) : staticSlice;
        m_constants.cascades[i] =
            CascadeLayout::MakeData(basis, shapes[i], cascade.placement, settings.casterDistance, camera, slice);

        ShadowDepthTarget target;
        target.texture = maps;
        target.viewProjection =
            CascadeLayout::MakeViewProjection(basis, shapes[i], cascade.placement, settings.casterDistance, camera);
        const float maxError = settings.maxErrorTexels * static_cast<float>(shapes[i].texelSize);
        const auto draw = [&](std::uint32_t casterFlag) {
            const CullingView view = CullingView::ForShadowMap(target.viewProjection, maxError, casterFlag,
                                                               inputs.culling, inputs.isUsingClusters);
            SceneDrawLists lists;
            lists.instances =
                m_instanceCulling.AddPasses(graph, inputs.gpuScene, inputs.sceneBuffers, view, CullingPhase::Single,
                                            HzbView{}, nullptr, rendercore::RdgBufferId::Invalid);
            lists.clusters = m_clusterCulling.AddPasses(
                graph, inputs.sceneBuffers, lists.instances, view, meshlets, CullingPhase::Single, HzbView{}, nullptr,
                inputs.programs.GetCount() * MeshPipelineVariant::kCount, inputs.meshes.GetMaxNodeDepth(),
                rendercore::RdgBufferId::Invalid);
            m_depthPass.AddPasses(graph, target, inputs.programs, inputs.gpuScene, inputs.meshes, inputs.sceneBuffers,
                                  lists);
        };
        if (cascade.isDrawingStatic)
        {
            target.slice = staticSlice;
            target.load = rendercore::RdgLoad::Clear;
            draw(GpuInstanceData::kFlagStaticCaster);
            ++m_stats.staticCascades;
        }
        if (cascade.isDrawingMovable)
        {
            graph.AddPass("ShadowCopy", rendercore::RdgPassKind::Copy)
                .Read(maps, rendercore::RdgAccess::CopyRead, GetSlice(staticSlice))
                .Write(maps, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard, GetSlice(slice))
                .Execute([maps, staticSlice, slice](const rendercore::RdgPassContext& context) {
                    nvrhi::ITexture& texture = context.GetTexture(maps);
                    context.GetCommandList().copyTexture(&texture, nvrhi::TextureSlice().setArraySlice(slice), &texture,
                                                         nvrhi::TextureSlice().setArraySlice(staticSlice));
                });
            target.slice = slice;
            target.load = rendercore::RdgLoad::Keep;
            draw(GpuInstanceData::kFlagMovableCaster);
            ++m_stats.movableCascades;
        }
    }
}

} // namespace reality::renderer
