#include <RealityRenderer/Renderer/SceneRenderer.h>

#include "Deferred/DebugViewPass.h"
#include "Deferred/FrameBuffers.h"
#include "Deferred/GBuffer.h"
#include "Deferred/GeometryPasses.h"
#include "Deferred/MeshBindings.h"
#include "Deferred/MeshDrawList.h"
#include "Environment/DfgLut.h"
#include "Environment/EnvironmentMaps.h"
#include "Environment/SkyPass.h"
#include "Gizmos/GizmoDrawList.h"
#include "Gizmos/GizmoPass.h"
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
core::CVar<std::int32_t> CVarMeshLod("r.Mesh.Lod", 0,
                                     "Level of detail of every mesh, 0 is the most detailed. Limited to those it has.");
core::CVar<bool> CVarFrustumCulling("r.Culling.Frustum", true, "Does not draw what is outside of the view.");

// The value of a CVar whose enum has Count.
template <class Enum>
Enum GetEnum(const core::CVar<std::int32_t>& variable)
{
    return static_cast<Enum>(std::clamp(variable.Get(), 0, static_cast<std::int32_t>(Enum::Count) - 1));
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
    std::unique_ptr<MeshBindings> meshBindings;
    std::unique_ptr<GeometryPasses> geometry;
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
    MeshDrawList draws;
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
    impl->meshBindings = MeshBindings::Create(context);
    if (!impl->resources || !impl->frameBuffers || !impl->meshBindings)
    {
        return nullptr;
    }
    impl->geometry = GeometryPasses::Create(context, *impl->meshBindings);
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
        impl->outline = OutlinePass::Create(context, *impl->meshBindings, outputFormat);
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

    const auto lod = static_cast<std::uint32_t>(std::max(CVarMeshLod.Get(), 0));
    impl.draws.Build(scene, impl.relative, impl.resources->GetMeshes(), impl.resources->GetMaterials(), lod,
                     CVarFrustumCulling.Get());

    const rendercore::RdgBufferId instances = impl.frameBuffers->AddUploadPass(
        graph, FrameBuffers::MakeViewConstants(impl.relative.GetCamera(), camera.nearPlane, camera.extent),
        impl.draws.GetInstances());
    const bool canDraw = impl.areAssetsReady && instances != rendercore::RdgBufferId::Invalid
        && impl.meshBindings->Update(*impl.frameBuffers->GetViewBuffer(), *impl.frameBuffers->GetInstanceBuffer(),
                                     *impl.resources->GetMaterials().GetBuffer());
    const std::span<const MeshDraw> draws = canDraw ? impl.draws.GetDraws() : std::span<const MeshDraw>();

    const GBuffer gbuffer = GBuffer::Create(graph, camera.extent);
    impl.geometry->AddPasses(graph, gbuffer, instances, draws);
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

    if (canDraw && impl.outline && !impl.draws.GetSelectedDraws().empty())
    {
        impl.outline->AddPasses(graph, gbuffer, instances, impl.draws.GetSelectedDraws(), OutlineSettings::FromCVars(),
                                output);
    }
    impl.gizmoDraws.Build(scene.debugDraw, core::WorldOrigin(impl.relative.GetCamera().origin));
    impl.gizmos->AddPass(graph, impl.gizmoDraws, gbuffer.depth, output);

    impl.stats.meshes = static_cast<std::uint32_t>(scene.meshes.size());
    impl.stats.culledMeshes = impl.draws.GetCulledCount();
    impl.stats.draws = static_cast<std::uint32_t>(draws.size());
    impl.stats.triangles = 0;
    for (const MeshDraw& draw : draws)
    {
        impl.stats.triangles += draw.indexCount / 3;
    }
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
