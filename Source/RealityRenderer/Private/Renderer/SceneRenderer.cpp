#include <RealityRenderer/Renderer/SceneRenderer.h>

#include "Culling/CpuCulling.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Deferred/DebugViewPass.h"
#include "Deferred/DeferredGeometry.h"
#include "Deferred/FrameBuffers.h"
#include "Deferred/GBuffer.h"
#include "Deferred/SceneDrawLists.h"
#include "Environment/DfgLut.h"
#include "Environment/EnvironmentMaps.h"
#include "Environment/SkyPass.h"
#include "Gizmos/GizmoDrawList.h"
#include "Gizmos/GizmoPass.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/SceneBindings.h"
#include "Lighting/LightingInputs.h"
#include "Lighting/LightingPass.h"
#include "Outline/OutlinePass.h"
#include "Outline/OutlineSettings.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"
#include "Tonemap/TonemapPass.h"
#include "UI/UiDrawList.h"
#include "UI/UiPass.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>
#include <RealityRenderer/Renderer/TonemapMode.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>

namespace reality::renderer
{
namespace
{

core::CVar<std::int32_t> CVarDebugView(
    "r.Debug.View", static_cast<std::int32_t>(SceneDebugView::None),
    "Shows a channel instead of the image: 0 none, 1 base color, 2 normal, 3 roughness, 4 metallic, 5 reflectance, "
    "6 occlusion, 7 emissive, 8 depth.",
    core::CVarFlags::DevelopmentOnly);
core::CVar<std::int32_t> CVarTonemapMode(
    "r.Tonemap.Mode", static_cast<std::int32_t>(TonemapMode::PbrNeutral),
    "How the light becomes a color of the screen: 0 linear, only clamped, 1 Khronos PBR Neutral.");

// The value of a CVar whose enum has Count.
template <class Enum>
Enum GetEnum(const core::CVar<std::int32_t>& variable)
{
    return static_cast<Enum>(std::clamp(variable.Get(), 0, static_cast<std::int32_t>(Enum::Count) - 1));
}

bool HasChanges(const SceneAssetUpdates& updates) noexcept
{
    return !updates.loadedMeshes.empty() || !updates.loadedMaterials.empty() || !updates.loadedTextures.empty()
        || !updates.releasedMeshes.empty() || !updates.releasedMaterials.empty() || !updates.releasedTextures.empty();
}

} // namespace

struct SceneRenderer::Impl
{
    Impl(rhi::Device& device, rendercore::PipelineLibrary& pipelines, rhi::BindlessTables& tables,
         rhi::SamplerCache& samplers)
        : bindingSets(device)
        , context{device, pipelines, tables, samplers, bindingSets}
    {
    }

    rendercore::BindingSetCache bindingSets;
    RendererContext context; // The parts below refer to it.

    std::unique_ptr<SceneResources> resources;
    std::unique_ptr<FrameBuffers> frameBuffers;
    std::unique_ptr<GpuScene> gpuScene;
    std::unique_ptr<SceneBindings> sceneBindings;
    std::unique_ptr<CpuCulling> mainCulling;
    std::unique_ptr<CpuCulling> selectionCulling; // An object has the results of one view.
    std::unique_ptr<DeferredGeometry> geometry;
    std::unique_ptr<DebugViewPass> debugView;
    std::unique_ptr<DfgLut> dfg;
    std::unique_ptr<EnvironmentMaps> environment;
    std::unique_ptr<LightingPass> lighting;
    std::unique_ptr<SkyPass> sky;
    std::unique_ptr<TonemapPass> tonemap;
    std::unique_ptr<OutlinePass> outline; // nullptr if the device does not have its formats.
    std::unique_ptr<GizmoPass> gizmos;
    std::unique_ptr<UiPass> ui;

    RelativeScene relative;
    GizmoDrawList gizmoDraws;
    UiDrawList uiDraws;
    SceneRendererStats stats;
    bool areAssetsReady = true; // The last ApplyAssets. Otherwise the buffer of materials may lack some.
};

SceneRenderer::SceneRenderer(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

SceneRenderer::~SceneRenderer() = default;

std::unique_ptr<SceneRenderer> SceneRenderer::Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                     rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                     nvrhi::Format outputFormat)
{
    if (!GBuffer::IsSupported(device))
    {
        return nullptr;
    }
    auto impl = std::make_unique<Impl>(device, pipelines, tables, samplers);
    const RendererContext& context = impl->context;
    impl->resources = SceneResources::Create(context);
    impl->frameBuffers = FrameBuffers::Create(context);
    impl->gpuScene = GpuScene::Create(context);
    impl->sceneBindings = SceneBindings::Create(context);
    impl->mainCulling = CpuCulling::Create(context);
    impl->selectionCulling = CpuCulling::Create(context);
    if (!impl->resources || !impl->frameBuffers || !impl->gpuScene || !impl->sceneBindings || !impl->mainCulling
        || !impl->selectionCulling)
    {
        return nullptr;
    }
    impl->geometry = DeferredGeometry::Create(context, *impl->sceneBindings);
    impl->debugView = DebugViewPass::Create(context, outputFormat);
    impl->dfg = DfgLut::Create(context);
    impl->environment = EnvironmentMaps::Create(context);
    impl->lighting = LightingPass::Create(context, *impl->frameBuffers->GetViewBuffer());
    impl->sky = SkyPass::Create(context, *impl->frameBuffers->GetViewBuffer());
    impl->tonemap = TonemapPass::Create(context, outputFormat);
    impl->gizmos = GizmoPass::Create(context, *impl->frameBuffers->GetViewBuffer(), outputFormat);
    impl->ui = UiPass::Create(context, outputFormat);
    if (!impl->geometry || !impl->debugView || !impl->dfg || !impl->environment || !impl->lighting || !impl->sky
        || !impl->tonemap || !impl->gizmos || !impl->ui)
    {
        return nullptr;
    }
    if (OutlinePass::IsSupported(device))
    {
        impl->outline = OutlinePass::Create(context, *impl->sceneBindings, outputFormat);
        if (!impl->outline)
        {
            return nullptr;
        }
    }
    return std::unique_ptr<SceneRenderer>(new SceneRenderer(std::move(impl)));
}

bool SceneRenderer::ApplyAssets(const SceneAssetUpdates& updates)
{
    Impl& impl = *m_impl;
    impl.areAssetsReady = impl.resources->Apply(updates);
    if (HasChanges(updates))
    {
        impl.gpuScene->Invalidate();
    }
    impl.stats.loadedMeshes = static_cast<std::uint32_t>(impl.resources->GetMeshes().GetCount());
    impl.stats.loadedMaterials = static_cast<std::uint32_t>(impl.resources->GetMaterials().GetCount());
    impl.stats.loadedTextures = static_cast<std::uint32_t>(impl.resources->GetTextures().GetCount());
    return impl.areAssetsReady;
}

bool SceneRenderer::AddPasses(rendercore::RenderGraph& graph, const SceneProxy& scene, rendercore::RdgTextureId output)
{
    Impl& impl = *m_impl;
    if (!impl.relative.Build(scene))
    {
        return false;
    }
    const CameraProxy& camera = *scene.camera;
    REALITY_ASSERT(!camera.extent.IsEmpty());
    impl.bindingSets.BeginFrame();

    const RelativeCamera& relativeCamera = impl.relative.GetCamera();
    const MeshTables& meshes = impl.resources->GetMeshes();
    impl.gpuScene->Update(scene, impl.relative, *impl.resources, false);
    impl.frameBuffers->AddUploadPass(
        graph, FrameBuffers::MakeViewConstants(relativeCamera, camera.nearPlane, camera.extent));
    const SceneBufferIds sceneBuffers = impl.gpuScene->AddUploadPass(graph);
    const bool canDraw = impl.areAssetsReady && sceneBuffers.IsValid()
        && impl.sceneBindings->Update(*impl.frameBuffers->GetViewBuffer(), *impl.gpuScene, meshes,
                                      *impl.resources->GetMaterials().GetBuffer());

    const CullingView view = CullingView::FromCamera(relativeCamera, camera.nearPlane, camera.extent,
                                                     CullingSettings::FromCVars(), false);
    impl.mainCulling->Run(scene, *impl.gpuScene, meshes, view);
    SceneDrawLists lists;
    if (canDraw)
    {
        lists.instances = impl.mainCulling->AddUploadPasses(graph);
    }

    const GBuffer gbuffer = GBuffer::Create(graph, camera.extent);
    impl.geometry->AddDepthPass(graph, gbuffer, *impl.gpuScene, meshes, sceneBuffers, lists, true);
    impl.geometry->AddGBufferPass(graph, gbuffer, *impl.gpuScene, meshes, sceneBuffers, std::span(&lists, 1));
    // The views show the G-buffer, also the color of the scene, as the geometry passes leave it.
    const auto debugView = GetEnum<SceneDebugView>(CVarDebugView);
    if (debugView != SceneDebugView::None)
    {
        impl.debugView->AddPass(graph, gbuffer, debugView, output);
    }
    else
    {
        LightingInputs inputs;
        inputs.directionalLights = scene.directionalLights;
        inputs.exposure = impl.relative.GetCamera().exposure;
        inputs.dfg = impl.dfg->AddToGraph(graph);
        inputs.environmentTextures =
            impl.environment->AddToGraph(graph, scene.environment ? &*scene.environment : nullptr,
                                         impl.resources->GetTextures(), inputs.exposure, inputs.environment);
        impl.lighting->AddPass(graph, gbuffer, inputs);
        impl.sky->AddPass(graph, gbuffer, inputs.environment);
        impl.tonemap->AddPass(graph, gbuffer.sceneColor, GetEnum<TonemapMode>(CVarTonemapMode), output);
    }

    if (canDraw && impl.outline && std::ranges::any_of(scene.meshes, &MeshProxy::isSelected))
    {
        const OutlineSettings settings = OutlineSettings::FromCVars();
        if (settings.GetJumpPassCount() != 0)
        {
            impl.selectionCulling->Run(scene, *impl.gpuScene, meshes, view.ForSelection());
            SceneDrawLists selection;
            selection.instances = impl.selectionCulling->AddUploadPasses(graph);
            impl.outline->AddPasses(graph, gbuffer, *impl.gpuScene, meshes, sceneBuffers, selection, settings, output);
        }
    }
    impl.gizmoDraws.Build(scene.debugDraw, core::WorldOrigin(impl.relative.GetCamera().origin));
    impl.gizmos->AddPass(graph, impl.gizmoDraws, gbuffer.depth, output);

    impl.stats.meshes = static_cast<std::uint32_t>(scene.meshes.size());
    const CullingCounters& counters = impl.mainCulling->GetCounters();
    const bool isDrawing = lists.instances.commands != rendercore::RdgBufferId::Invalid;
    impl.stats.culledMeshes = counters.frustumCulledInstances;
    impl.stats.draws = isDrawing ? static_cast<std::uint32_t>(impl.mainCulling->GetCommands().size()) : 0;
    impl.stats.triangles = isDrawing ? counters.triangles : 0;
    return true;
}

void SceneRenderer::AddUiPass(rendercore::RenderGraph& graph, const UiProxy& ui, rendercore::RdgTextureId output)
{
    Impl& impl = *m_impl;
    impl.uiDraws.Build(ui, impl.resources->GetTextures());
    impl.ui->AddPass(graph, impl.uiDraws, output);
}

const SceneRendererStats& SceneRenderer::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::renderer
