#include <RealityRenderer/Renderer/SceneRenderer.h>

#include "Deferred/DebugViewPass.h"
#include "Deferred/FrameBuffers.h"
#include "Deferred/GBuffer.h"
#include "Deferred/GeometryPasses.h"
#include "Deferred/MeshBindings.h"
#include "Deferred/MeshDrawList.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>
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
core::CVar<std::int32_t> CVarMeshLod("r.Mesh.Lod", 0,
                                     "Level of detail of every mesh, 0 is the most detailed. Limited to those it has.");
core::CVar<bool> CVarFrustumCulling("r.Culling.Frustum", true, "Does not draw what is outside of the view.");

SceneDebugView GetDebugView()
{
    const auto view = static_cast<SceneDebugView>(
        std::clamp(CVarDebugView.Get(), 0, static_cast<std::int32_t>(SceneDebugView::Count) - 1));
    // Until there is lighting (Ticket 5.6), the final image is the base color.
    return view == SceneDebugView::None ? SceneDebugView::BaseColor : view;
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

    RelativeScene relative;
    MeshDrawList draws;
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
    if (!impl->geometry || !impl->debugView)
    {
        return nullptr;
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
    impl.debugView->AddPass(graph, gbuffer, GetDebugView(), output);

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

const SceneRendererStats& SceneRenderer::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::renderer
