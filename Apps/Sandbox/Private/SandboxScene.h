#pragma once

#include <RealityEngine/Application/LoadProgress.h>
#include "SandboxFlashlight.h"
#include "SandboxGizmos.h"
#include "SandboxLights.h"
#include "SandboxMaterials.h"
#include "SandboxMotion.h"
#include "SceneEntities.h"
#include "SelectionLabel.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>

namespace reality::core
{
class AssetLoader;
class InputSystem;
class LooseAssetSource;
class ThreadPool;
} // namespace reality::core

namespace reality::engine
{
class ConsoleCommands;
class FreeCameraSystem;
class GameLoop;
class SceneExtractor;
} // namespace reality::engine

namespace reality::renderer
{
struct SceneProxy;
}

namespace reality::sandbox
{

class SandboxHud;
class SandboxSceneFile;
class VillageMotion;

// The 3D scene on the Game Thread: its world and systems, the loads of its assets and the extraction of its
// proxy, with the lights, the gizmos and the 2D of the demo. One of its meshes may be selected, with its outline.
//
// CVar sys.Sandbox.Village, read by Create: the reference scene of docs/architecture/performance.md, the cooked
// Scenes/Village.rscene (see VillageBuilder), alone, in place of the one of the demo. Defaults to false; the benchmark always uses it.
//
// Lifetime: the ThreadPool and the InputSystem must outlive it, and it must outlive the proxies that it fills.
// Threads: the Game Thread.
class SandboxScene
{
public:
    // nullptr, logged, if there are no cooked assets, or the village is asked for and cannot be loaded.
    static std::unique_ptr<SandboxScene> Create(const std::filesystem::path& assetDirectory,
                                                core::ThreadPool& workers, core::InputSystem& input,
                                                bool isBenchmark);
    ~SandboxScene();

    SandboxScene(const SandboxScene&) = delete;
    SandboxScene& operator=(const SandboxScene&) = delete;

    // "scene.save", "scene.load" and those of SandboxMaterials. The scene must outlive the calls.
    void RegisterCommands(engine::ConsoleCommands& commands);

    // Whether the free camera obeys the input.
    void SetCameraControl(bool isEnabled) noexcept;
    void ResetCamera();

    // Selects the next mesh, or none after the last one.
    void SelectNext();
    // Nothing if none is selected.
    std::optional<SelectionLabel> GetSelection() const;

    // One frame of the game. seconds: of the frame, for the gizmos and the 2D.
    void Update(std::chrono::steady_clock::time_point now, float seconds);

    // One frame of the benchmark, in place of Update: where everything is at that time of the game, seconds, with the camera at
    // that part of VillageRoute.
    void UpdateBenchmark(double time, double progress);

    // What is still loading of what the last Extract drew; something before the first one.
    engine::LoadProgress GetLoadProgress() const;

    // Exactly once per frame of the RenderThread, after Update. extent: empty if the scene is not going to be
    // shown, and then the proxy has no camera.
    void Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy);

private:
    SandboxScene(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers,
                 core::InputSystem& input);

    void BuildDemo();
    bool LoadVillage(const std::filesystem::path& file);
    void LoadScene(const std::filesystem::path& file);
    // Finds again the entities that change, after a load.
    void FindEntities();

    // Declaration order: each one is destroyed before what it uses.
    std::unique_ptr<core::LooseAssetSource> m_source;
    std::unique_ptr<core::AssetLoader> m_loader;
    std::unique_ptr<engine::GameLoop> m_loop;
    std::unique_ptr<engine::SceneExtractor> m_extractor;
    SandboxMaterials m_materials; // It uses the extractor.
    engine::FreeCameraSystem* m_freeCamera = nullptr; // Owned by the schedule of the loop.
    std::unique_ptr<SandboxSceneFile> m_file; // It uses the loader and the world of the loop. Null in the village.
    SceneEntities m_entities;
    std::unique_ptr<SandboxHud> m_hud; // It uses the loader. Null in the village.
    std::unique_ptr<VillageMotion> m_village; // Null in the demo.
    double m_villageTime = 0.0;
    SandboxGizmos m_gizmos;
    SandboxLights m_lights;
    SandboxFlashlight m_flashlight;
    SandboxMotion m_motion;
    std::size_t m_selected = 0; // In m_entities.props; its size means none.
    float m_seconds = 0.0f; // Of the last Update.
    bool m_isExtracted = false;
};

} // namespace reality::sandbox
