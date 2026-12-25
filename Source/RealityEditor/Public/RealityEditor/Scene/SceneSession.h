#pragma once

#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneSessionStatus.h>
#include <RealityEngine/Application/LoadProgress.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityRHI/Platform/Extent2D.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace reality::core
{
class AssetLoader;
class ThreadPool;
}

namespace reality::engine
{
class SceneExtractor;
class World;
struct RenderMeshInfo;
struct SceneContext;
}

namespace reality::renderer
{
struct SceneProxy;
}

namespace reality::editor
{

class EditorCamera;
class PickMeshes;

// The scene that is being edited, with what it takes to open it and to draw it: the World, the ids, the types, the
// prefabs, the assets and the SceneExtractor.
//
// There is no GameLoop: nothing moves by itself while editing. The game gets a World of its own (Ticket E.15).
//
// Opening is all or nothing: the new scene is made in a new World, which replaces the previous one only when it is
// complete. So a World and its entities are only valid until the next Update: keep SceneEntityId, not Entity.
//
// Saving: see SceneDocument.
//
// Ownership: the application. The ThreadPool must outlive it, and it must outlive the proxies that it fills.
// Threads: the Game Thread. It waits for the file of the scene, but never for the assets.
class SceneSession final : public IEditedScene
{
public:
    // With a DefaultScene, Ready. nullptr, with the reason logged, if assetDirectory has no cooked assets.
    static std::unique_ptr<SceneSession> Create(const std::filesystem::path& assetDirectory, core::ThreadPool& workers);
    ~SceneSession() override;

    SceneSession(const SceneSession&) = delete;
    SceneSession& operator=(const SceneSession&) = delete;

    // Draws from now on with the assets of another directory, such as after cooking them again: the scene stays as it
    // is. false, with the reason logged, and nothing changes, if it has no cooked assets.
    bool ReloadAssets(const std::filesystem::path& assetDirectory);

    // Replaces the scene with a DefaultScene, without file.
    void New();

    // Starts to open a .rscene; a relative path is of the current directory. A failure is seen here at once, or in a later Update.
    void Open(const std::filesystem::path& file);

    // As Open of copy, but the scene is then the one of original (empty: without file), and IsRecovered.
    void OpenRecovery(const std::filesystem::path& copy, const std::filesystem::path& original);

    // The file of the scene from now on, after saving it there. Changes the name, not the generation.
    void SetFile(const std::filesystem::path& file);

    // Once the failure has been shown to the user: from Failed to Ready.
    void ClearError() noexcept;

    bool IsRecovered() const noexcept override;

    SceneSessionStatus GetStatus() const noexcept;
    const std::string& GetError() const noexcept; // For the user. Empty unless Failed.

    // The name of the file without extension, or "Untitled".
    const std::string& GetName() const noexcept;
    const std::filesystem::path& GetFile() const noexcept; // Empty if it has none.

    // Changes each time that another World takes the place of the previous one. For whoever keeps something of it.
    std::uint64_t GetGeneration() const noexcept override;

    engine::World& GetWorld() noexcept;
    const engine::World& GetWorld() const noexcept;
    engine::SceneContext GetContext() noexcept override; // For editing. Valid until the next Update.
    const engine::RenderMeshInfo* FindMesh(core::AssetId mesh) const override;
    std::size_t GetEntityCount() const;

    // To pick the triangles of the meshes of this scene.
    PickMeshes& GetPickMeshes() noexcept;

    // Of the first camera of the scene, for EditorCamera::SetOptics; the default one if there is none.
    engine::CameraComponent GetViewOptics() const;

    // Puts camera where the first camera of the scene is; only its pose changes. false, and nothing changes, without one.
    bool GetStartPose(EditorCamera& camera) const;

    // Once per frame, before Extract: the loads, the entities that were destroyed later, and the hierarchy.
    void Update();

    // Assets of the last Extract that cannot be drawn yet, neither failed.
    std::uint32_t GetPendingAssets() const noexcept;

    // Exactly once for each frame of the RenderThread, also if extent is empty. See SceneExtractor::Extract.
    void Extract(const EditorCamera& camera, rhi::Extent2D extent, renderer::SceneProxy& proxy);

    // In place of Extract in a frame that shows another world, such as the preview of an asset, seen by camera. The
    // assets of the scene stay loaded. world: with its transforms up to date.
    void ExtractPreview(const engine::World& world, const EditorCamera& camera, rhi::Extent2D extent,
                        renderer::SceneProxy& proxy);

    // A second image of the frame, of another world, such as a thumbnail: after Extract or ExtractPreview. See
    // SceneExtractor::ExtractView. world: with its transforms up to date. extent: not empty.
    engine::LoadProgress ExtractOffscreen(const engine::World& world, const EditorCamera& camera, rhi::Extent2D extent,
                                          renderer::SceneProxy& proxy);

    // To give it drafts of materials.
    engine::SceneExtractor& GetExtractor() noexcept;

    // Of the assets that are drawn, to read one. Valid until ReloadAssets.
    core::AssetLoader& GetLoader() noexcept;

private:
    struct Impl;
    explicit SceneSession(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editor
