#include "Shadows/LocalShadows.h"

#include "Culling/CullingPhase.h"
#include "Culling/CullingSettings.h"
#include "Culling/CullingView.h"
#include "Culling/InstanceCulling.h"
#include "Deferred/SceneDrawLists.h"
#include "ForwardPlus/PunctualLightDistance.h"
#include "GpuScene/GpuScene.h"
#include "GpuScene/MeshTables.h"
#include "Material/MaterialPrograms.h"
#include "Meshlets/ClusterCulling.h"
#include "Meshlets/MeshletSettings.h"
#include "RendererContext.h"
#include "Resources/GpuFactory.h"
#include "ShaderTypes/GpuInstanceData.h"
#include "Shadows/LocalShadowLayout.h"
#include "Shadows/LocalShadowsInputs.h"
#include "Shadows/ShadowCeilingPass.h"
#include "Shadows/ShadowDepthPass.h"
#include "Shadows/ShadowDepthTarget.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>
#include <ShaderLayouts/Lighting/DeferredLighting.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::Lighting::DeferredLighting::LocalShadowData::Matches<LocalShadowData>());
static_assert(shaderlayout::Lighting::DeferredLighting::LocalShadowFaceData::Matches<LocalShadowFaceData>());

constexpr std::uint32_t kLightCapacity = 64;

nvrhi::TextureSubresourceSet GetSlice(std::uint32_t slice) noexcept
{
    return nvrhi::TextureSubresourceSet(0, 1, slice, 1);
}

void FindMovers(const RelativeScene& relative, const GpuScene& scene, std::vector<LocalShadowMover>& movers)
{
    movers.clear();
    const std::span<const std::uint32_t> slots = scene.GetProxySlots();
    const std::span<const std::uint8_t> moved = scene.GetMovedProxies();
    const std::span<const GpuInstanceData> instances = scene.GetInstances();
    for (const MeshInstance& mesh : relative.GetMeshes())
    {
        const std::uint32_t slot = slots[mesh.proxyIndex];
        if (slot != GpuScene::kNoSlot && (instances[slot].flags & GpuInstanceData::kFlagMovableCaster) != 0)
        {
            movers.push_back({mesh.bounds, slot, moved[mesh.proxyIndex] != 0});
        }
    }
}

// Restores parts of the composed slice of a page from the static one.
void AddCopyPass(rendercore::RenderGraph& graph, rendercore::RdgTextureId atlas, std::uint32_t from, std::uint32_t to,
                 std::vector<TexelRect> rects)
{
    graph.AddPass("LocalShadowCopy", rendercore::RdgPassKind::Copy)
        .Read(atlas, rendercore::RdgAccess::CopyRead, GetSlice(from))
        .Write(atlas, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Keep, GetSlice(to))
        .Execute([atlas, from, to, copied = std::move(rects)](const rendercore::RdgPassContext& context) {
            nvrhi::ITexture& texture = context.GetTexture(atlas);
            for (const TexelRect& rect : copied)
            {
                nvrhi::TextureSlice slice;
                slice.setOrigin(rect.left, rect.top).setSize(rect.right - rect.left, rect.bottom - rect.top);
                context.GetCommandList().copyTexture(&texture, nvrhi::TextureSlice(slice).setArraySlice(to), &texture,
                                                     nvrhi::TextureSlice(slice).setArraySlice(from));
            }
        });
}

} // namespace

LocalShadows::LocalShadows(const RendererContext& context, InstanceCulling& instanceCulling,
                           ClusterCulling& clusterCulling, ShadowDepthPass& depthPass) noexcept
    : m_context(context)
    , m_instanceCulling(instanceCulling)
    , m_clusterCulling(clusterCulling)
    , m_depthPass(depthPass)
    , m_atlas(context)
{
}

LocalShadows::~LocalShadows() = default;

std::unique_ptr<LocalShadows> LocalShadows::Create(const RendererContext& context, InstanceCulling& instanceCulling,
                                                   ClusterCulling& clusterCulling, ShadowDepthPass& depthPass)
{
    std::unique_ptr<LocalShadows> shadows(new LocalShadows(context, instanceCulling, clusterCulling, depthPass));
    shadows->m_ceilingPass = ShadowCeilingPass::Create(context);
    shadows->m_lightBuffer =
        DynamicBuffer::Create(context, "Local shadows", static_cast<std::uint32_t>(sizeof(LocalShadowData)), kLightCapacity);
    shadows->m_faceBuffer =
        DynamicBuffer::Create(context, "Local shadow faces", static_cast<std::uint32_t>(sizeof(LocalShadowFaceData)),
                              kLightCapacity * LocalShadowShape::kMaxFaces);
    nvrhi::TextureDesc desc;
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.format = ShadowAtlas::kFormat;
    desc.isRenderTarget = true;
    desc.debugName = "No shadow atlas";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    shadows->m_noAtlas = GpuFactory::CreateTexture(context.device, desc);
    const bool isReady =
        shadows->m_ceilingPass && shadows->m_lightBuffer && shadows->m_faceBuffer && shadows->m_noAtlas;
    return isReady ? std::move(shadows) : nullptr;
}

LocalShadowView LocalShadows::AddPasses(rendercore::RenderGraph& graph, const LocalShadowsInputs& inputs)
{
    m_stats = {};
    m_lights.clear();
    m_faces.clear();
    m_shadowOfLight.assign(inputs.scene.punctualLights.size(), LocalShadowView::kNoShadow);
    LocalShadowSettings settings = LocalShadowSettings::FromCVars(m_context.device.GetCaps().maxTextureSize2D);
    const ShadowFilterSettings filter = ShadowFilterSettings::FromCVars();
    const bool isEnabled = settings.isEnabled && settings.maxLights != 0
        && std::ranges::any_of(inputs.scene.punctualLights, &PunctualLightProxy::isCastingShadows);
    // Without shadows there is no memory for them either.
    const ShadowAtlas::UpdateResult result = m_atlas.Update(settings.atlasSize, isEnabled ? settings.atlasPages : 0);
    LocalShadowView view;
    if (isEnabled && inputs.canDraw && result != ShadowAtlas::UpdateResult::Failed)
    {
        view.atlas = m_atlas.Import(graph);
        view.ceilings = m_atlas.ImportCeilings(graph);
        settings.atlasSize = m_atlas.GetSize(); // It may be less than what was asked for.
        settings.maxSide = std::min(settings.maxSide, settings.atlasSize);
        const bool hasCeilings = filter.filter == ShadowFilter::Pcss;
        if (result == ShadowAtlas::UpdateResult::Created || (hasCeilings && !m_hasCeilings))
        {
            m_cache.Reset(); // The ceilings of what is kept have not been computed.
        }
        if (inputs.culling.forcedLod != m_forcedLod)
        {
            m_cache.Invalidate();
        }
        m_forcedLod = inputs.culling.forcedLod;
        m_hasCeilings = hasCeilings;

        FindMovers(inputs.relative, inputs.gpuScene, m_movers);
        const std::span<const LocalShadowRequest> requests =
            m_planner.Update(inputs.scene.punctualLights, inputs.relative.GetCamera(), inputs.focalPixels, settings,
                             filter, PunctualLightDistance::FromCVars());
        m_cache.Update({inputs.scene.punctualLights, requests, settings, filter, inputs.staticChanges, m_movers,
                        inputs.relative.GetCamera().origin});
        AddMaps(graph, inputs, settings, filter, view);
        MakeData(inputs, settings, filter);
        m_stats.waitingLights = m_cache.GetWaitingCount();
        const std::uint64_t capacity = std::uint64_t{settings.atlasSize} * settings.atlasSize * settings.atlasPages;
        m_stats.usedAtlasPercent = static_cast<std::uint32_t>(m_cache.GetUsedTexels() * 100 / capacity);
    }
    else
    {
        m_cache.Reset();
        m_planner.Reset();
        view.atlas = graph.ImportTexture("NoShadowAtlas", *m_noAtlas);
        view.ceilings = view.atlas;
    }

    // The shaders bind the buffers also when there is nothing to read in them.
    view.lights = m_lights.empty() ? m_lightBuffer->Import(graph)
                                   : m_lightBuffer->AddUploadPass(graph, std::as_bytes(std::span(m_lights)));
    view.faces = m_faces.empty() ? m_faceBuffer->Import(graph)
                                 : m_faceBuffer->AddUploadPass(graph, std::as_bytes(std::span(m_faces)));
    view.shadowOfLight = m_shadowOfLight;
    return view;
}

void LocalShadows::AddMaps(rendercore::RenderGraph& graph, const LocalShadowsInputs& inputs,
                           const LocalShadowSettings& settings, const ShadowFilterSettings& filter,
                           const LocalShadowView& view)
{
    const glm::dvec3& camera = inputs.relative.GetCamera().origin;
    MeshletSettings meshlets = inputs.meshlets;
    meshlets.isConeCulling = false; // Both faces are drawn.
    std::array<std::vector<TexelRect>, std::size_t{2} * LocalShadowSettings::kMaxPages> changed; // By slice.

    const auto draw = [&](const LocalShadowWork& work) {
        const LocalShadowEntry& entry = m_cache.GetEntries()[work.entry];
        const LocalShadowMap& map = work.isPrevious ? entry.previous : entry.map;
        const LocalShadowMap::Face& tiles = map.faces[work.face];
        const bool isStatic = work.kind == LocalShadowWork::Kind::Static;
        const auto makeTarget = [&](const ShadowTile& tile, float focal) {
            ShadowDepthTarget target;
            target.texture = view.atlas;
            target.slice = isStatic ? m_atlas.GetStaticSlice(tile.page) : m_atlas.GetComposedSlice(tile.page);
            target.rect = tile.GetRect();
            target.load = work.kind == LocalShadowWork::Kind::Movable ? rendercore::RdgLoad::Keep
                                                                      : rendercore::RdgLoad::Clear;
            target.viewProjection =
                LocalShadowLayout::MakeViewProjection(map.shape, work.face, tile.side, focal, camera);
            return target;
        };
        const auto getFocal = [&](std::uint32_t side) {
            return LocalShadowLayout::GetFocal(map.shape, side,
                                               LocalShadowLayout::GetBorder(map.shape, side, settings, filter));
        };
        const float focal = getFocal(map.side);
        std::array<ShadowDepthTarget, 2> targets; // The second one, without texture if there is no wide tile.
        targets[0] = makeTarget(tiles.tile, focal);
        if (!tiles.wideTile.IsEmpty())
        {
            targets[1] = makeTarget(tiles.wideTile, getFocal(tiles.wideTile.side));
        }

        std::uint32_t flags = GpuInstanceData::kFlagCaster;
        if (work.kind != LocalShadowWork::Kind::Direct)
        {
            flags = isStatic ? GpuInstanceData::kFlagStaticCaster : GpuInstanceData::kFlagMovableCaster;
        }
        // The wide tile sees more than the other one, whatever is around it, and both are drawn from the same lists.
        const float tangent = map.shape.tanHalfAngle;
        const float errorScale = focal * std::sqrt(1.0f + 2.0f * tangent * tangent) / settings.maxErrorTexels;
        const CullingView cullingView = CullingView::ForPunctualShadow(
            tiles.wideTile.IsEmpty() ? targets[0].viewProjection : targets[1].viewProjection,
            glm::vec3(map.shape.position - camera), map.shape.nearPlane, errorScale, flags, inputs.culling,
            inputs.isUsingClusters);
        SceneDrawLists lists;
        lists.instances =
            m_instanceCulling.AddPasses(graph, inputs.gpuScene, inputs.sceneBuffers, cullingView, CullingPhase::Single,
                                        HzbView{}, nullptr, rendercore::RdgBufferId::Invalid);
        lists.clusters = m_clusterCulling.AddPasses(
            graph, inputs.sceneBuffers, lists.instances, cullingView, meshlets, CullingPhase::Single, HzbView{}, nullptr,
            inputs.programs.GetCount() * MeshPipelineVariant::kCount, inputs.meshes.GetMaxNodeDepth(),
            rendercore::RdgBufferId::Invalid);
        for (const ShadowDepthTarget& target : targets)
        {
            if (target.texture == rendercore::RdgTextureId::Invalid)
            {
                continue;
            }
            m_depthPass.AddPasses(graph, target, inputs.programs, inputs.gpuScene, inputs.meshes, inputs.sceneBuffers,
                                  lists);
            const bool isWide = &target == &targets[1];
            changed[target.slice].push_back(work.kind == LocalShadowWork::Kind::Movable
                                               ? (isWide ? work.wideRestored.GetUnion(work.wideDrawn)
                                                         : work.restored.GetUnion(work.drawn))
                                               : target.rect);
        }
        (isStatic ? m_stats.staticFaces : m_stats.movableFaces) += 1;
    };

    // The static ones go first. Between them and the others, all the copies.
    const std::span<const LocalShadowWork> work = m_cache.GetWork();
    const auto firstLater = std::ranges::find_if(
        work, [](const LocalShadowWork& item) { return item.kind != LocalShadowWork::Kind::Static; });
    std::for_each(work.begin(), firstLater, draw);

    std::array<std::vector<TexelRect>, LocalShadowSettings::kMaxPages> restored;
    std::for_each(firstLater, work.end(), [&](const LocalShadowWork& item) {
        const LocalShadowEntry& entry = m_cache.GetEntries()[item.entry];
        const LocalShadowMap::Face& tiles = (item.isPrevious ? entry.previous : entry.map).faces[item.face];
        if (!item.restored.IsEmpty())
        {
            restored[tiles.tile.page].push_back(item.restored);
        }
        if (!item.wideRestored.IsEmpty())
        {
            restored[tiles.wideTile.page].push_back(item.wideRestored);
        }
    });
    for (std::uint32_t page = 0; page < restored.size(); ++page)
    {
        if (!restored[page].empty())
        {
            AddCopyPass(graph, view.atlas, m_atlas.GetStaticSlice(page), m_atlas.GetComposedSlice(page),
                        std::move(restored[page]));
        }
    }
    std::for_each(firstLater, work.end(), draw);

    if (!m_hasCeilings)
    {
        return;
    }
    for (std::uint32_t slice = 0; slice < changed.size(); ++slice)
    {
        if (!changed[slice].empty())
        {
            m_ceilingPass->AddPass(graph, view.atlas, slice, view.ceilings, slice, changed[slice], settings.atlasSize);
        }
    }
}

void LocalShadows::MakeData(const LocalShadowsInputs& inputs, const LocalShadowSettings& settings,
                            const ShadowFilterSettings& filter)
{
    const glm::dvec3& camera = inputs.relative.GetCamera().origin;
    const std::span<const LocalShadowEntry> entries = m_cache.GetEntries();

    const auto addFaces = [&](const LocalShadowMap& map) {
        const auto first = static_cast<std::uint32_t>(m_faces.size());
        const auto add = [&](const LocalShadowMap::Face& face, const ShadowTile& tile) {
            const float focal = LocalShadowLayout::GetFocal(
                map.shape, tile.side, LocalShadowLayout::GetBorder(map.shape, tile.side, settings, filter));
            const std::uint32_t slice =
                face.isComposed ? m_atlas.GetComposedSlice(tile.page) : m_atlas.GetStaticSlice(tile.page);
            LocalShadowFaceData& data = m_faces.emplace_back(LocalShadowLayout::MakeFaceData(
                map.shape, tile, map.neededSide, focal, slice, settings, filter, inputs.culling.maxErrorPixels));
            data.debugState = (tile.side << LocalShadowFaceData::kSideShift)
                | (face.isComposed ? LocalShadowFaceData::kStateComposed : LocalShadowFaceData::kStateKept);
        };
        for (std::uint32_t face = 0; face < map.shape.faceCount; ++face)
        {
            add(map.faces[face], map.faces[face].tile);
        }
        for (std::uint32_t face = 0; face < map.shape.faceCount; ++face)
        {
            if (!map.faces[face].wideTile.IsEmpty())
            {
                m_faces[first + face].wideFace = static_cast<std::uint32_t>(m_faces.size());
                add(map.faces[face], map.faces[face].wideTile);
            }
        }
        return first;
    };
    for (const LocalShadowEntry& entry : entries)
    {
        m_shadowOfLight[entry.light] = static_cast<std::uint32_t>(m_lights.size());
        const PunctualLightProxy& light = inputs.scene.punctualLights[entry.light];
        LocalShadowData& data = m_lights.emplace_back();
        if (entry.map.side != 0)
        {
            data = LocalShadowLayout::MakeData(entry.map.shape, light.sourceRadius, camera);
            data.firstFace = addFaces(entry.map);
            data.previousBlend = entry.previousBlend;
            data.firstPreviousFace = entry.previousBlend > 0.0f ? addFaces(entry.previous) : data.firstFace;
            ++m_stats.lights;
        }
        data.strength = entry.strength;
        data.readiness = entry.readiness;
    }
    for (const LocalShadowWork& work : m_cache.GetWork())
    {
        const LocalShadowData& data = m_lights[work.entry];
        LocalShadowFaceData& face = m_faces[(work.isPrevious ? data.firstPreviousFace : data.firstFace) + work.face];
        const std::uint32_t side = face.debugState >> LocalShadowFaceData::kSideShift;
        face.debugState = (side << LocalShadowFaceData::kSideShift) | LocalShadowFaceData::kStateDrawn;
    }
}

} // namespace reality::renderer
