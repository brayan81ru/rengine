#include <RealityRenderer/Renderer/SceneRenderer.h>

#include "Culling/CpuCulling.h"
#include "Culling/CullingReadback.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Culling/InstanceCulling.h"
#include "Deferred/DebugViewPass.h"
#include "Deferred/DeferredGeometry.h"
#include "Deferred/FrameBuffers.h"
#include "Deferred/GBuffer.h"
#include "Deferred/PreviousCamera.h"
#include "Deferred/SceneDrawLists.h"
#include "Deferred/TemporalJitter.h"
#include "Environment/DfgLut.h"
#include "Environment/EnvironmentMaps.h"
#include "Environment/SkyPass.h"
#include "ForwardPlus/ForwardPass.h"
#include "ForwardPlus/LightGrid.h"
#include "ForwardPlus/LightGridSettings.h"
#include "ForwardPlus/TranslucentDrawList.h"
#include "Gizmos/GizmoDrawList.h"
#include "Gizmos/GizmoPass.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "Hzb/HzbPass.h"
#include "Hzb/HzbView.h"
#include "Lighting/LightingInputs.h"
#include "Lighting/LightingPass.h"
#include "Material/IMaterialPass.h"
#include "Material/MaterialFileReader.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "Meshlets/ClusterCulling.h"
#include "Meshlets/MeshletSettings.h"
#include "Outline/OutlinePass.h"
#include "Outline/OutlineSettings.h"
#include "Preview/TexturePreviewPass.h"
#include "RayTracing/RayTracingDebugPass.h"
#include "RayTracing/RayTracingMeshes.h"
#include "RayTracing/RayTracingScene.h"
#include "RayTracing/RayTracingView.h"
#include "Renderer/SharedRenderResources.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/SceneResources.h"
#include "Shadows/CascadedShadows.h"
#include "Shadows/CascadedShadowsInputs.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/LocalShadowDebugPass.h"
#include "Shadows/LocalShadows.h"
#include "Shadows/LocalShadowsInputs.h"
#include "Shadows/RayShadowSettings.h"
#include "Shadows/RayTracedShadows.h"
#include "Shadows/ShadowDebugPass.h"
#include "Shadows/ShadowDepthPass.h"
#include "Shadows/ShadowMaskPass.h"
#include "Tonemap/TonemapPass.h"
#include "UI/UiDrawList.h"
#include "UI/UiPass.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Math/Frustum.h>
#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/RayTracing/BlasPoolStats.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>
#include <RealityRenderer/Renderer/TonemapMode.h>
#include <RealityRenderer/Scene/MeshInstance.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace reality::renderer
{
namespace
{

core::CVar<std::int32_t> CVarDebugView(
    "r.Debug.View", static_cast<std::int32_t>(SceneDebugView::None),
    "Shows a channel instead of the image: 0 none, 1 base color, 2 normal, 3 roughness, 4 metallic, 5 reflectance, "
    "6 occlusion, 7 emissive, 8 depth, 9 shadow cascades, 10 shadow texels, 11 shadow penumbra, 12 shadow "
    "visibility; of the point and spot lights: 13 shadow texels, 14 shadow penumbra, 15 shadow visibility, 16 number of "
    "shadows, 17 shadow atlas; of rays from the camera, with r.RayTracing.Enabled: 18 base color, 19 difference of "
    "distance with the depth: red nearer, blue farther; 20 motion since the previous frame.",
    core::CVarFlags::DevelopmentOnly);
core::CVar<std::int32_t> CVarTonemapMode(
    "r.Tonemap.Mode", static_cast<std::int32_t>(TonemapMode::PbrNeutral),
    "How the light becomes a color of the screen: 0 linear, only clamped, 1 Khronos PBR Neutral.",
                                         core::CVarFlags::None, {.m_min = 0, .m_max = 1});

core::CVar<bool> CVarTranslucents("r.ForwardPlus.Translucents", true, "Draws the materials that blend.");

// The value of a CVar whose enum has Count.
template <class Enum>
Enum GetEnum(const core::CVar<std::int32_t>& variable)
{
    return static_cast<Enum>(std::clamp(variable.Get(), 0, static_cast<std::int32_t>(Enum::Count) - 1));
}

// The outline costs several passes over the whole image. Whether the GPU will draw something is not known here, but the
// selected meshes are few.
std::ptrdiff_t CountSelectionInView(const SceneProxy& scene, const RelativeScene& relative)
{
    const core::Frustum frustum(relative.GetCamera().viewProjection);
    return std::ranges::count_if(relative.GetMeshes(), [&](const MeshInstance& instance) {
        return scene.meshes[instance.proxyIndex].isSelected && frustum.Intersects(instance.bounds);
    });
}

bool IsSupported(const core::MaterialShaderRegistry& registry)
{
    for (const core::ShaderBaseDesc* const base : registry.GetShaderBases())
    {
        if (base->m_hasCustomData)
        {
            REALITY_LOG(LogRenderer, Error, "The shader base {} writes custom data, which is not supported yet",
                        base->m_name);
            return false;
        }
    }
    return true;
}

// Those of the opaque objects of the scene, visible or not. The standard one is always there.
std::vector<std::uint32_t> GetShadingModels(const DrawBatches& batches, const MaterialPrograms& programs)
{
    std::vector<std::uint32_t> models{MaterialPrograms::kStandardShadingModel};
    const std::span<const DrawBatches::Range> ranges = batches.GetBucketRanges();
    for (std::uint32_t bucket = 0; bucket < ranges.size(); ++bucket)
    {
        if (ranges[bucket].count == 0)
        {
            continue;
        }
        const auto program = static_cast<MaterialProgramId>(bucket / MeshPipelineVariant::kCount);
        const std::uint32_t model = programs.GetShadingModel(*programs.Get(programs.GetUsable(program)).shaderBase);
        if (std::ranges::find(models, model) == models.end())
        {
            models.push_back(model);
        }
    }
    return models;
}

GpuCullingStats MakeStats(const CullingCounters& counters) noexcept
{
    GpuCullingStats stats;
    stats.instances = counters.instances;
    stats.frustumCulledInstances = counters.frustumCulledInstances;
    stats.occludedInstances = counters.occludedInstances;
    stats.visibleInstances = counters.visibleInstances;
    stats.clusters = counters.clusters;
    stats.culledClusters = counters.culledClusters;
    stats.occludedClusters = counters.occludedClusters;
    stats.visibleClusters = counters.visibleClusters;
    stats.triangles = counters.triangles;
    stats.droppedItems = counters.droppedItems;
    return stats;
}

} // namespace

struct SceneRenderer::Impl
{
    explicit Impl(std::shared_ptr<SharedRenderResources> usedShared)
        : shared(std::move(usedShared))
        , context(shared->GetContext())
        , cullingReadback(context)
    {
    }

    ~Impl() { shared->RemovePasses(materialPasses); }

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    // Once in each frame that draws, before anything else of the assets: another view may have been the one that applied
    // them, also in frames in which this one did not draw.
    void AdoptAssets()
    {
        if (assetsVersion != shared->GetVersion())
        {
            assetsVersion = shared->GetVersion();
            gpuScene->Invalidate();
        }
        if (rayTracing && shared->GetRayTracingMeshes() == nullptr)
        {
            rayTracing.reset();
            rayTracingDebug.reset(); // Its views show the final image.
            rayTracedShadows.reset();
            stats.rayTracingMeshes = 0;
            stats.rayTracingInstances = 0;
            stats.rayTracingMeshMemory = 0;
        }
        stats.loadedMeshes = static_cast<std::uint32_t>(resources->GetMeshes().GetCount());
        stats.loadedMaterials = static_cast<std::uint32_t>(resources->GetMaterials().GetCount());
        stats.loadedTextures = static_cast<std::uint32_t>(resources->GetTextures().GetCount());
    }

    // The objects of a view that are drawn, without occlusion. onCpu: of that view. counters: Invalid if nobody counts.
    SceneDrawLists AddCulling(rendercore::RenderGraph& graph, const SceneProxy& scene,
                              const SceneBufferIds& sceneBuffers, const CullingView& view,
                              const MeshletSettings& meshlets, bool isOnCpu, CpuCulling& onCpu,
                              rendercore::RdgBufferId counters)
    {
        if (isOnCpu)
        {
            onCpu.Run(scene, *gpuScene, resources->GetMeshes(), view);
            return {onCpu.AddUploadPasses(graph), {}};
        }
        return AddCullingPhase(graph, sceneBuffers, view, meshlets, CullingPhase::Single, HzbView{}, nullptr, counters);
    }

    // The same with the compute shaders. The parameters are those of InstanceCulling and ClusterCulling.
    SceneDrawLists AddCullingPhase(rendercore::RenderGraph& graph, const SceneBufferIds& sceneBuffers,
                                   const CullingView& view, const MeshletSettings& meshlets, CullingPhase phase,
                                   const HzbView& hzbView, const SceneDrawLists* first, rendercore::RdgBufferId counters)
    {
        SceneDrawLists lists;
        lists.instances =
            instanceCulling->AddPasses(graph, *gpuScene, sceneBuffers, view, phase, hzbView,
                                       first != nullptr ? &first->instances : nullptr, counters);
        lists.clusters = clusterCulling->AddPasses(graph, sceneBuffers, lists.instances, view, meshlets, phase, hzbView,
                                                   first != nullptr ? &first->clusters : nullptr,
                                                   programs->GetCount() * MeshPipelineVariant::kCount,
                                                   resources->GetMeshes().GetMaxNodeDepth(), counters);
        return lists;
    }

    // The shadow of the Sun, its maps and its mask, and the maps of the other lights. view: the main one. canDraw: otherwise
    // there are no shadows. rays: if valid, the shadow of the Sun is traced with them. areCascadesNeeded: something else
    // reads them, so they are drawn also then.
    void AddShadows(rendercore::RenderGraph& graph, const SceneProxy& scene, const SceneBufferIds& sceneBuffers,
                    const GBuffer& gbuffer, const CullingSettings& settings, const MeshletSettings& meshlets,
                    const CullingView& view, bool canDraw, const RayTracingView& rays, bool areCascadesNeeded,
                    LightingInputs& inputs)
    {
        const MeshTables& meshes = resources->GetMeshes();
        const MaterialLibrary& materials = resources->GetMaterials();
        // What the maps that are kept were drawn with.
        const std::uint32_t programsVersion = programs->GetVersion();
        const std::uint32_t maskVersion = materials.GetMaskVersion();
        if (programsVersion != shadowProgramsVersion || maskVersion != shadowMaskVersion)
        {
            shadows->Invalidate();
            localShadows->Invalidate();
            shadowProgramsVersion = programsVersion;
            shadowMaskVersion = maskVersion;
        }
        const bool canDrawShadows = canDraw && shadowDepth->Update(*gpuScene, meshes, *materials.GetBuffer());
        if (canDrawShadows)
        {
            inputs.shadowedLight = CascadedShadows::FindLight(scene.directionalLights);
        }
        const DirectionalLightProxy* const sun =
            inputs.shadowedLight ? &scene.directionalLights[*inputs.shadowedLight] : nullptr;
        const RayShadowSettings rayShadowSettings = RayShadowSettings::FromCVars();
        const bool isTraced = rayTracedShadows && sun != nullptr && rays.IsValid() && rayShadowSettings.isEnabled
            && CascadeSettings::FromCVars(context.device.GetCaps().maxTextureSize2D).isEnabled
            && rayTracedShadows->Prepare(gbuffer.extent);
        if (!isTraced && rayTracedShadows)
        {
            rayTracedShadows->Invalidate();
        }
        if (isTraced && !areCascadesNeeded)
        {
            shadows->Invalidate();
        }
        inputs.shadows = shadows->AddPasses(
            graph, {scene, relative, *gpuScene, gpuScene->GetStaticCasterChanges(), sceneBuffers, meshes, *programs,
                    settings, meshlets, view.isUsingClusters, 1.0f / view.errorScale,
                    isTraced && !areCascadesNeeded ? nullptr : sun});
        inputs.sunVisibility = isTraced
            ? rayTracedShadows->AddPasses(graph, gbuffer, sceneBuffers, rays, relative.GetCamera(), *sun,
                                          rayShadowSettings, scene.camera->nearPlane)
            : shadowMask->AddPass(graph, gbuffer, inputs.shadows);
        stats.isSunShadowRayTraced = isTraced;
        stats.staticShadowCascades = shadows->GetStats().staticCascades;
        stats.movableShadowCascades = shadows->GetStats().movableCascades;

        const float focalPixels = 0.5f * static_cast<float>(gbuffer.extent.height)
            * std::abs(relative.GetCamera().projection[1][1]);
        inputs.localShadows = localShadows->AddPasses(
            graph, {scene, relative, *gpuScene, gpuScene->GetStaticCasterChanges(), sceneBuffers, meshes, *programs,
                    settings, meshlets, view.isUsingClusters, focalPixels, canDrawShadows});
        const LocalShadows::Stats& localStats = localShadows->GetStats();
        stats.shadowedLights = localStats.lights;
        stats.staticShadowFaces = localStats.staticFaces;
        stats.movableShadowFaces = localStats.movableFaces;
        stats.waitingShadowLights = localStats.waitingLights;
        stats.usedShadowAtlasPercent = localStats.usedAtlasPercent;
    }

    // The BLAS and the TLAS of the scene, after GpuScene::Update. Without ray tracing, Invalid. The view that it returns
    // lacks the error of the main view.
    RayTracingView AddRayTracing(rendercore::RenderGraph& graph, const SceneProxy& scene)
    {
        if (!rayTracing)
        {
            return {};
        }
        RayTracingView view;
        view.tlas = rayTracing->AddBuildPass(graph, scene, *gpuScene, programs);
        view.indices = resources->GetMeshes().GetIndexBuffer();
        const rhi::BlasPoolStats& blasStats = shared->GetRayTracingMeshes()->GetStats();
        stats.rayTracingMeshes = blasStats.count;
        stats.rayTracingInstances = rayTracing->GetInstanceCount();
        stats.rayTracingMeshMemory = blasStats.byteSize;
        return view;
    }

    // Nothing of the previous frame is useful for the next one: it is of another scene, or there is a gap between them.
    void DropHistory() noexcept
    {
        previousCamera.reset();
        frame = 0;
        hzb->Invalidate();
        gpuScene->DropHistory();
        shadows->Reset();
        localShadows->Reset();
        if (rayTracedShadows)
        {
            rayTracedShadows->Reset();
        }
    }

    // wanted: SceneViewSettings::debugView. That or r.Debug.View, or the final image if it needs rays and there are none, or while its pipelines are not ready.
    SceneDebugView GetDebugView(std::optional<SceneDebugView> wanted, const RayTracingView& rays)
    {
        const SceneDebugView view =
            wanted && REALITY_SHIPPING == 0 ? *wanted : GetEnum<SceneDebugView>(CVarDebugView);
        REALITY_ASSERT(view >= SceneDebugView::None && view < SceneDebugView::Count);
        if (!IsRayTracingView(view))
        {
            const bool isReady = view == SceneDebugView::None
                || (IsLocalShadowView(view)    ? localShadowDebug->Prepare()
                        : IsShadowView(view) ? shadowDebug->Prepare()
                                             : debugView->Prepare());
            return isReady ? view : SceneDebugView::None;
        }
        if (!rayTracingDebug && !hasLoggedRayTracingView)
        {
            hasLoggedRayTracingView = true;
            REALITY_LOG(LogRenderer, Warning,
                        "The debug view {} needs ray tracing, which is off or not supported: the final image is shown",
                        static_cast<std::int32_t>(view));
        }
        return rayTracingDebug && rays.IsValid() && rayTracingDebug->Prepare() ? view : SceneDebugView::None;
    }

    std::shared_ptr<SharedRenderResources> shared;
    const RendererContext& context; // Of shared. The parts below refer to it.
    MaterialPrograms* programs = nullptr; // Of shared, as the next one, once its passes have been added.
    const SceneResources* resources = nullptr;
    std::uint64_t assetsVersion = 0; // See AdoptAssets.
    CullingReadback cullingReadback;

    std::unique_ptr<FrameBuffers> frameBuffers;
    std::unique_ptr<GpuScene> gpuScene;
    std::unique_ptr<SceneBindings> sceneBindings;
    std::unique_ptr<InstanceCulling> instanceCulling;
    std::unique_ptr<ClusterCulling> clusterCulling;
    std::unique_ptr<HzbPass> hzb;
    // Instead of the previous one with r.Culling.OnCpu. An object has the results of one view.
    std::unique_ptr<CpuCulling> mainCpuCulling;
    std::unique_ptr<CpuCulling> selectionCpuCulling;
    std::unique_ptr<DeferredGeometry> geometry;
    std::unique_ptr<ForwardPass> forward;
    std::unique_ptr<ShadowDepthPass> shadowDepth;
    std::unique_ptr<OutlinePass> outline; // nullptr if the device does not have its formats.
    std::vector<IMaterialPass*> materialPasses; // The four passes above, once they are in programs.
    std::unique_ptr<RayTracingScene> rayTracing; // nullptr without ray tracing.
    std::unique_ptr<RayTracingDebugPass> rayTracingDebug; // Only with rayTracing. nullptr if it failed.
    std::unique_ptr<DebugViewPass> debugView;
    std::unique_ptr<CascadedShadows> shadows;
    std::unique_ptr<LocalShadows> localShadows;
    std::unique_ptr<ShadowMaskPass> shadowMask;
    std::unique_ptr<RayTracedShadows> rayTracedShadows; // nullptr without ray tracing, or if it failed.
    std::unique_ptr<ShadowDebugPass> shadowDebug;
    std::unique_ptr<LocalShadowDebugPass> localShadowDebug;
    std::unique_ptr<DfgLut> dfg;
    std::unique_ptr<EnvironmentMaps> environment;
    std::unique_ptr<LightGrid> lightGrid;
    std::unique_ptr<LightingPass> lighting;
    std::unique_ptr<SkyPass> sky;
    std::unique_ptr<TonemapPass> tonemap;
    std::unique_ptr<GizmoPass> gizmos;
    std::unique_ptr<UiPass> ui;
    std::unique_ptr<TexturePreviewPass> texturePreview;

    RelativeScene relative;
    std::optional<PreviousCamera> previousCamera;
    std::uint64_t frame = 0;
    std::optional<std::uint64_t> viewKey = 0; // Of the previous frame. Empty: it was not of a scene.
    TranslucentDrawList translucentDraws;
    GizmoDrawList gizmoDraws;
    UiDrawList uiDraws;
    SceneRendererStats stats;
    std::uint32_t shadowProgramsVersion = 0; // See AddShadows.
    std::uint32_t shadowMaskVersion = 0;
    std::uint32_t otherFailedPipelines = 0; // Required ones of others, from before this. See FinishCreation.
    bool hasLoggedRayTracingView = false; // See GetDebugView.
};

SceneRenderer::SceneRenderer(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

SceneRenderer::~SceneRenderer() = default;

std::unique_ptr<SceneRenderer> SceneRenderer::Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                     rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                     const core::MaterialShaderRegistry& registry,
                                                     rendercore::GeneratedShaderSource& generated,
                                                     nvrhi::Format outputFormat, bool hasTools)
{
    if (!GBuffer::IsSupported(device) || !IsSupported(registry))
    {
        return nullptr;
    }
    return CreateFrom(
        std::make_shared<SharedRenderResources>(device, pipelines, tables, samplers, registry, generated), outputFormat,
        hasTools);
}

std::unique_ptr<SceneRenderer> SceneRenderer::CreateView(nvrhi::Format outputFormat)
{
    return CreateFrom(m_impl->shared, outputFormat, false);
}

std::unique_ptr<SceneRenderer> SceneRenderer::CreateFrom(std::shared_ptr<SharedRenderResources> shared,
                                                         nvrhi::Format outputFormat, bool hasTools)
{
    auto impl = std::make_unique<Impl>(std::move(shared));
    const RendererContext& context = impl->context;
    impl->otherFailedPipelines = context.pipelines.GetProgress().Get(rendercore::PipelineUrgency::Required).failed;
    impl->frameBuffers = FrameBuffers::Create(context);
    impl->gpuScene = GpuScene::Create(context);
    impl->sceneBindings = SceneBindings::Create(context);
    impl->mainCpuCulling = CpuCulling::Create(context);
    impl->selectionCpuCulling = CpuCulling::Create(context);
    if (!impl->frameBuffers || !impl->gpuScene || !impl->sceneBindings || !impl->mainCpuCulling
        || !impl->selectionCpuCulling)
    {
        return nullptr;
    }
    impl->instanceCulling = InstanceCulling::Create(context, *impl->sceneBindings);
    impl->clusterCulling = ClusterCulling::Create(context, *impl->sceneBindings);
    impl->hzb = HzbPass::Create(context);
    if (!impl->instanceCulling || !impl->clusterCulling || !impl->hzb)
    {
        return nullptr;
    }

    // The passes that draw with the shaders of the materials, those shaders, and then the materials.
    impl->geometry = DeferredGeometry::Create(context, *impl->sceneBindings);
    impl->forward = ForwardPass::Create(context, *impl->sceneBindings);
    impl->shadowDepth = ShadowDepthPass::Create(context);
    if (!impl->geometry || !impl->forward || !impl->shadowDepth)
    {
        return nullptr;
    }
    std::vector<IMaterialPass*> materialPasses{impl->geometry.get(), impl->forward.get(), impl->shadowDepth.get()};
    if (OutlinePass::IsSupported(context.device))
    {
        impl->outline = OutlinePass::Create(context, *impl->sceneBindings, outputFormat, hasTools);
        if (!impl->outline)
        {
            return nullptr;
        }
        materialPasses.push_back(impl->outline.get());
    }
    impl->materialPasses = std::move(materialPasses);
    if (!impl->shared->AddPasses(impl->materialPasses))
    {
        return nullptr;
    }
    impl->programs = &impl->shared->GetPrograms();
    impl->resources = &impl->shared->GetResources();
    impl->assetsVersion = impl->shared->GetVersion();

    if (const RayTracingMeshes* const meshes = impl->shared->GetRayTracingMeshes())
    {
        impl->rayTracing = RayTracingScene::Create(context, *meshes); // Without it the renderer works the same.
        if (impl->rayTracing)
        {
            impl->rayTracingDebug = RayTracingDebugPass::Create(context, *impl->sceneBindings, outputFormat);
        }
    }

    impl->debugView = DebugViewPass::Create(context, outputFormat);
    impl->shadows = CascadedShadows::Create(context, *impl->instanceCulling, *impl->clusterCulling, *impl->shadowDepth);
    impl->localShadows =
        LocalShadows::Create(context, *impl->instanceCulling, *impl->clusterCulling, *impl->shadowDepth);
    impl->shadowMask = ShadowMaskPass::Create(context, *impl->frameBuffers->GetViewBuffer());
    impl->shadowDebug = ShadowDebugPass::Create(context, *impl->frameBuffers->GetViewBuffer(), outputFormat);
    impl->localShadowDebug =
        LocalShadowDebugPass::Create(context, *impl->frameBuffers->GetViewBuffer(), outputFormat);
    if (impl->rayTracing)
    {
        // Without it the cascades are used.
        impl->rayTracedShadows =
            RayTracedShadows::Create(context, *impl->sceneBindings, *impl->frameBuffers->GetViewBuffer());
        if (impl->rayTracedShadows && RayShadowSettings::FromCVars().isEnabled)
        {
            impl->rayTracedShadows->PreparePipelines();
        }
    }
    impl->dfg = DfgLut::Create(context);
    impl->environment = EnvironmentMaps::Create(context);
    impl->lightGrid = LightGrid::Create(context);
    impl->lighting = LightingPass::Create(context, *impl->frameBuffers->GetViewBuffer(), *impl->programs);
    impl->sky = SkyPass::Create(context, *impl->frameBuffers->GetViewBuffer());
    impl->tonemap = TonemapPass::Create(context, outputFormat);
    impl->gizmos = GizmoPass::Create(context, *impl->frameBuffers->GetViewBuffer(), outputFormat, hasTools);
    impl->ui = UiPass::Create(context, outputFormat);
    impl->texturePreview = TexturePreviewPass::Create(context, outputFormat);
    if (!impl->shadows || !impl->localShadows || !impl->shadowMask || !impl->shadowDebug
        || !impl->localShadowDebug)
    {
        return nullptr;
    }
    if (!impl->debugView || !impl->dfg || !impl->environment || !impl->lightGrid
        || !impl->lighting || !impl->sky || !impl->tonemap || !impl->gizmos || !impl->ui
        || !impl->texturePreview)
    {
        return nullptr;
    }
    std::unique_ptr<SceneRenderer> renderer(new SceneRenderer(std::move(impl)));
    // Without workers, everything has been created already.
    return renderer->HasFailedPipelines() ? nullptr : std::move(renderer);
}

bool SceneRenderer::HasFailedPipelines() const
{
    const rendercore::PipelineProgress progress = m_impl->context.pipelines.GetProgress();
    const std::uint32_t failed =
        progress.Get(rendercore::PipelineUrgency::Required).failed - m_impl->otherFailedPipelines;
    if (failed != 0)
    {
        REALITY_LOG(LogRenderer, Error, "The renderer cannot work without {} pipelines that could not be created", failed);
    }
    return failed != 0;
}

bool SceneRenderer::FinishCreation()
{
    REALITY_ASSERT_MSG(
        m_impl->context.pipelines.GetProgress().Get(rendercore::PipelineUrgency::Required).IsFinished(),
        "The required pipelines are still being created");
    return !HasFailedPipelines();
}

void SceneRenderer::Prewarm(std::span<const core::MaterialProgramRef> programs,
                            std::span<const core::GeneratedMaterialShader> generated)
{
    // Their code first: Prewarm asks for their pipelines.
    for (const core::GeneratedMaterialShader& shader : generated)
    {
        static_cast<void>(MaterialFileReader::AddCode(shader, m_impl->shared->GetGenerated()));
    }
    m_impl->programs->Prewarm(programs, generated);
}

std::span<const core::MaterialProgramRef> SceneRenderer::GetUnforeseenPrograms() const noexcept
{
    return m_impl->programs->GetUnforeseen();
}

bool SceneRenderer::ApplyAssets(const SceneAssetUpdates& updates)
{
    const bool isApplied = m_impl->shared->Apply(updates);
    m_impl->AdoptAssets();
    return isApplied;
}

bool SceneRenderer::AddPasses(rendercore::RenderGraph& graph, const SceneProxy& scene, rendercore::RdgTextureId output)
{
    Impl& impl = *m_impl;
    if (!impl.relative.Build(scene))
    {
        impl.hzb->Invalidate();
        impl.previousCamera.reset();
        return false;
    }
    const CameraProxy& camera = *scene.camera;
    REALITY_ASSERT(!camera.extent.IsEmpty());
    if (impl.viewKey != scene.view.key)
    {
        impl.DropHistory();
        impl.viewKey = scene.view.key;
    }
    impl.AdoptAssets();

    const RelativeCamera& relativeCamera = impl.relative.GetCamera();
    const MeshTables& meshes = impl.resources->GetMeshes();
    const CullingSettings settings = CullingSettings::FromCVars(scene.view.forcedLod);
    MeshletSettings meshlets = MeshletSettings::FromCVars(impl.context.device.GetCaps());
    if (!impl.programs->AreMeshletsReady())
    {
        meshlets.backend = ClusterBackend::IndexBuffer; // The image is the same.
    }
    // CpuCulling and r.Mesh.Lod only know the LODs.
    const bool isUsingClusters =
        meshlets.isEnabled && !settings.isOnCpu && settings.forcedLod < 0 && meshes.GetMaxNodeDepth() != 0;
    impl.gpuScene->Update(scene, impl.relative, *impl.resources, isUsingClusters);
    RayTracingView rays = impl.AddRayTracing(graph, scene);
    impl.frameBuffers->AddUploadPass(
        graph, FrameBuffers::MakeViewConstants(relativeCamera, camera.nearPlane, camera.extent,
                                               impl.previousCamera ? &*impl.previousCamera : nullptr,
                                               TemporalJitter::Get(impl.frame++)));
    impl.previousCamera = PreviousCamera{relativeCamera.viewProjection, relativeCamera.origin};
    const SceneBufferIds sceneBuffers = impl.gpuScene->AddUploadPass(graph);
    const bool canDraw = impl.shared->AreAssetsReady() && sceneBuffers.IsValid()
        && impl.sceneBindings->Update(*impl.frameBuffers->GetViewBuffer(), *impl.gpuScene, meshes,
                                      *impl.resources->GetMaterials().GetBuffer());

    const CullingView view =
        CullingView::FromCamera(relativeCamera, camera.nearPlane, camera.extent, settings, isUsingClusters);
    if (canDraw)
    {
        rays.receiverError = 1.0f / view.errorScale;
    }
    else
    {
        rays = {}; // Its hits would find the data of other objects.
    }
    const rendercore::RdgBufferId counters =
        settings.isOnCpu ? rendercore::RdgBufferId::Invalid : impl.cullingReadback.BeginFrame(graph);
    const bool isOcclusionCulling =
        canDraw && settings.isOcclusionCulling && impl.hzb->BeginFrame(graph, relativeCamera, camera.extent);
    std::array<SceneDrawLists, 2> phases; // The second one, only with occlusion.
    SceneDrawLists& lists = phases[0];
    if (isOcclusionCulling)
    {
        lists = impl.AddCullingPhase(graph, sceneBuffers, view, meshlets, CullingPhase::First, impl.hzb->GetPrevious(),
                                     nullptr, counters);
    }
    else
    {
        impl.hzb->Invalidate();
        if (canDraw)
        {
            lists = impl.AddCulling(graph, scene, sceneBuffers, view, meshlets, settings.isOnCpu, *impl.mainCpuCulling,
                                    counters);
        }
    }

    const GBuffer gbuffer = GBuffer::Create(graph, camera.extent);
    impl.geometry->AddDepthPass(graph, gbuffer, *impl.programs, *impl.gpuScene, meshes, sceneBuffers, lists, true);
    if (isOcclusionCulling)
    {
        const HzbView hzb = impl.hzb->AddPasses(graph, gbuffer.depth);
        phases[1] = impl.AddCullingPhase(graph, sceneBuffers, view, meshlets, CullingPhase::Second, hzb, &lists,
                                          counters);
        impl.geometry->AddDepthPass(graph, gbuffer, *impl.programs, *impl.gpuScene, meshes, sceneBuffers, phases[1],
                                    false);
    }
    if (!settings.isOnCpu)
    {
        impl.cullingReadback.AddCopyPass(graph, counters);
    }
    impl.geometry->AddGBufferPass(graph, gbuffer, *impl.programs, *impl.gpuScene, meshes, sceneBuffers, phases);
    // The views show the G-buffer, also the color of the scene, as the geometry passes leave it.
    impl.stats.punctualLights = 0;
    impl.stats.translucentDraws = 0;
    const SceneDebugView debugView = impl.GetDebugView(scene.view.debugView, rays);
    impl.stats.staticShadowCascades = 0;
    impl.stats.movableShadowCascades = 0;
    impl.stats.shadowedLights = 0;
    impl.stats.staticShadowFaces = 0;
    impl.stats.movableShadowFaces = 0;
    impl.stats.waitingShadowLights = 0;
    impl.stats.usedShadowAtlasPercent = 0;
    impl.stats.isSunShadowRayTraced = false;
    LightingInputs inputs;
    // Before the shadows: the translucent surfaces read the cascades, also when the Sun is traced.
    const bool hasTranslucents = debugView == SceneDebugView::None && canDraw && CVarTranslucents.Get();
    if (hasTranslucents)
    {
        impl.translucentDraws.Build(scene, *impl.gpuScene, meshes, *impl.resources, view);
    }
    const bool isLocalShadowView = IsLocalShadowView(debugView);
    if (debugView == SceneDebugView::None || IsShadowView(debugView) || isLocalShadowView)
    {
        const bool areCascadesNeeded =
            IsShadowView(debugView) || (hasTranslucents && !impl.translucentDraws.GetDraws().empty());
        impl.AddShadows(graph, scene, sceneBuffers, gbuffer, settings, meshlets, view, canDraw, rays,
                        areCascadesNeeded, inputs);
    }
    else
    {
        if (impl.rayTracedShadows)
        {
            impl.rayTracedShadows->Invalidate();
        }
        impl.shadows->Invalidate();
        impl.localShadows->Invalidate();
    }
    if (debugView == SceneDebugView::None || isLocalShadowView)
    {
        inputs.lightGrid = impl.lightGrid->AddPasses(graph, scene, relativeCamera, camera.nearPlane, camera.extent,
                                                     LightGridSettings::FromCVars(),
                                                     inputs.localShadows.shadowOfLight);
        impl.stats.punctualLights = impl.lightGrid->GetLightCount();
    }
    if (isLocalShadowView)
    {
        impl.localShadowDebug->AddPass(graph, gbuffer, inputs.lightGrid, inputs.localShadows, *inputs.shadows.constants,
                                       debugView, output);
    }
    else if (IsShadowView(debugView))
    {
        impl.shadowDebug->AddPass(graph, gbuffer, inputs.shadows, inputs.sunVisibility, debugView, output);
    }
    else if (IsRayTracingView(debugView))
    {
        impl.rayTracingDebug->AddPass(graph, gbuffer, sceneBuffers, rays, relativeCamera, debugView, output);
    }
    else if (debugView != SceneDebugView::None)
    {
        impl.debugView->AddPass(graph, gbuffer, debugView, output);
    }
    else
    {
        inputs.directionalLights = scene.directionalLights;
        inputs.exposure = impl.relative.GetCamera().exposure;
        inputs.dfg = impl.dfg->AddToGraph(graph);
        inputs.environmentTextures =
            impl.environment->AddToGraph(graph, scene.environment ? &*scene.environment : nullptr,
                                         impl.resources->GetTextures(), inputs.exposure, inputs.environment);
        impl.lighting->AddPass(graph, gbuffer, inputs, GetShadingModels(impl.gpuScene->GetBatches(), *impl.programs));
        impl.sky->AddPass(graph, gbuffer, inputs.environment);
        if (hasTranslucents)
        {
            const std::span<const TranslucentDraw> draws = impl.translucentDraws.GetDraws();
            impl.forward->AddPass(graph, gbuffer, *impl.programs, meshes, sceneBuffers, inputs, draws);
            impl.stats.translucentDraws = static_cast<std::uint32_t>(draws.size());
        }
        impl.tonemap->AddPass(graph, gbuffer.sceneColor, GetEnum<TonemapMode>(CVarTonemapMode), output);
    }

    const std::ptrdiff_t selectedCount = canDraw && impl.outline ? CountSelectionInView(scene, impl.relative) : 0;
    if (selectedCount != 0)
    {
        const OutlineSettings outline = OutlineSettings::FromCVars();
        if (outline.GetJumpPassCount() != 0 && impl.outline->Prepare(*impl.programs))
        {
            const SceneDrawLists selection =
                impl.AddCulling(graph, scene, sceneBuffers, view.ForSelection(), meshlets, settings.isOnCpu,
                                *impl.selectionCpuCulling, rendercore::RdgBufferId::Invalid);
            impl.outline->AddPasses(graph, gbuffer, *impl.programs, *impl.gpuScene, meshes, sceneBuffers, selection,
                                    outline, selectedCount > 1, output);
        }
    }
    impl.gizmoDraws.Build(scene.debugDraw, core::WorldOrigin(impl.relative.GetCamera().origin));
    impl.gizmos->AddPass(graph, impl.gizmoDraws, gbuffer.depth, output);

    impl.stats.meshes = static_cast<std::uint32_t>(scene.meshes.size());
    const bool isDrawing = lists.HasInstances();
    impl.stats.draws =
        isDrawing ? static_cast<std::uint32_t>(impl.gpuScene->GetBatches().GetCommands().size()) : 0;
    if (settings.isOnCpu)
    {
        impl.stats.culling = canDraw ? MakeStats(impl.mainCpuCulling->GetCounters()) : GpuCullingStats{};
    }
    else
    {
        impl.stats.culling = MakeStats(impl.cullingReadback.Get());
    }
    impl.stats.culledMeshes = impl.stats.culling.frustumCulledInstances;
    impl.stats.triangles = impl.stats.culling.triangles;
    return true;
}

void SceneRenderer::AddTexturePreviewPass(rendercore::RenderGraph& graph, const TexturePreviewProxy& preview,
                                          rendercore::RdgTextureId output)
{
    Impl& impl = *m_impl;
    DropHistory(); // The scene may have changed a lot when it is drawn again.
    impl.texturePreview->AddPass(graph, impl.resources->GetTextures(), preview, output);
}

void SceneRenderer::DropHistory() noexcept
{
    m_impl->viewKey.reset();
}

void SceneRenderer::AddUiPass(rendercore::RenderGraph& graph, const UiProxy& ui, rendercore::RdgTextureId output)
{
    Impl& impl = *m_impl;
    impl.uiDraws.Build(ui, impl.resources->GetTextures());
    impl.ui->AddPass(graph, impl.uiDraws, output);
}

nvrhi::ITexture* SceneRenderer::FindTexture(core::AssetId id) const noexcept
{
    const GpuTexture* const texture = m_impl->resources->GetTextures().Find(id);
    return texture != nullptr ? texture->texture.Get() : nullptr;
}

const SceneRendererStats& SceneRenderer::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::renderer
