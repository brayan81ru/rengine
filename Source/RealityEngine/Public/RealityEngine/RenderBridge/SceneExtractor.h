#pragma once

#include <RealityEngine/RenderBridge/RenderAssets.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityRHI/Platform/Extent2D.h>

#include <cstddef>
#include <span>

namespace reality::core
{
class AssetLoader;
}

namespace reality::renderer
{
struct SceneProxy;
struct UiProxy;
}

namespace reality::engine
{

class World;

// The bridge between the ECS and the renderer: copies into a SceneProxy what has to be drawn. The only place where
// both meet.
//
// Ownership: the application, one for each renderer.
// Lifetime: the AssetLoader must outlive it.
// Threads: the Game Thread, between RenderThread::BeginFrame and EndFrame.
class SceneExtractor
{
public:
    explicit SceneExtractor(core::AssetLoader& loader)
        : m_assets(loader)
    {
    }

    SceneExtractor(const SceneExtractor&) = delete;
    SceneExtractor& operator=(const SceneExtractor&) = delete;

    // Another source of assets, see RenderAssets::Reload.
    void Reload(core::AssetLoader& loader, std::span<const core::AssetId> changed) { m_assets.Reload(loader, changed); }

    // See RenderAssets::SetMaterialDraft.
    bool SetMaterialDraft(core::AssetId material, std::span<const std::byte> bytes)
    {
        return m_assets.SetMaterialDraft(material, bytes);
    }
    void ClearMaterialDraft(core::AssetId material) { m_assets.ClearMaterialDraft(material); }

    // The assets of this world do not expire while the following Extract draw another one, such as a preview.
    // nullptr: none. The world must outlive those calls.
    void KeepLoaded(const World* world) noexcept { m_keptWorld = world; }

    // Replaces all of proxy. Exactly once for each frame of the RenderThread, also if nothing will be drawn, because
    // the changes of the assets are given only once. After GameLoop::Tick: the world transforms must be up to date
    // (asserted).
    //
    // camera: with a transform and a CameraComponent; otherwise the proxy has no camera.
    // extent: of the image, in pixels. Empty, such as while minimized: without camera too.
    //
    // The environment is the one of the first EnvironmentComponent. If it has a texture that cannot be used yet, the
    // proxy has no environment: a sky of a single color would be a flash of light.
    //
    // Positions stay in double: renderer::RelativeScene makes them relative to the camera, on the Render Thread.
    // A slot without material, neither in the component nor in the mesh, has core::EngineContent::kDefaultMaterial.
    // Meshes with a SelectedComponent are marked as selected. The debug draw and the UI are left empty: they are added
    // after this call, with core::DebugDrawQueue::CopyTo and ExtractUi.
    void Extract(const World& world, Entity camera, rhi::Extent2D extent, renderer::SceneProxy& proxy);

    // Another view in the same frame, of another world: as Extract, without a camera, which the caller adds. After Extract,
    // any number of times. proxy.assets is left empty: the assets of all the worlds are in the proxy of Extract.
    //
    // The progress is of what this world uses, and not of what those in its UI do. GetLoadProgress does not count what only
    // these views use, so that nobody waits for it.
    LoadProgress ExtractView(const World& world, renderer::SceneProxy& proxy);

    // Adds to the proxy the quads whose texture can be used, in their order, and starts the load of the others, which
    // are left out until then. After Extract in the same frame; it may be called several times.
    void ExtractUi(const renderer::UiProxy& ui, renderer::SceneProxy& proxy);

    // For a texture that is drawn by itself, such as the one of the texture editor: starts its load and keeps it, see
    // RenderAssets::UseTexture. In every frame that draws it, after Extract.
    void UseTexture(core::AssetId texture) { static_cast<void>(m_assets.UseTexture(texture)); }

    // As UseTexture for a view out of sight, such as the thumbnail of a texture or of a font: how far that texture is, with
    // m_failed if it cannot be loaded. As those of ExtractView, GetLoadProgress does not count it. After Extract.
    LoadProgress UseViewTexture(core::AssetId texture)
    {
        m_assets.BeginView();
        static_cast<void>(m_assets.UseTexture(texture));
        return m_assets.EndView();
    }

    // See RenderAssets::GetProgress. After Extract.
    LoadProgress GetLoadProgress() const noexcept { return m_assets.GetProgress(); }

    // Bounds and slots of a mesh that is being drawn, see RenderAssets::FindMesh.
    const RenderMeshInfo* FindMesh(core::AssetId mesh) const { return m_assets.FindMesh(mesh); }

    // To change the materials while the game runs. The next Extract sends the changes. A system that needs it receives it
    // when it is created. Lives as long as this object.
    MaterialParameters& GetMaterialParameters() noexcept { return m_assets.GetMaterialParameters(); }

private:
    RenderAssets m_assets;
    const World* m_keptWorld = nullptr;
};

} // namespace reality::engine
