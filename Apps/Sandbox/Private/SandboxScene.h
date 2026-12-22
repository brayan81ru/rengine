#pragma once

#include "SceneEntities.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <chrono>
#include <filesystem>
#include <memory>

namespace reality::core
{
class AssetLoader;
class InputSystem;
class LooseAssetSource;
class ThreadPool;
} // namespace reality::core

namespace reality::engine
{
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

// The 3D scene on the Game Thread: its world and systems, the loads of its assets and the extraction of its
// proxy.
//
// Lifetime: the ThreadPool and the InputSystem must outlive it, and it must outlive the proxies that it fills.
// Threads: the Game Thread.
class SandboxScene
{
public:
    // nullptr, logged, if there are no cooked assets.
    static std::unique_ptr<SandboxScene> Create(const std::filesystem::path& assetDirectory,
                                                core::ThreadPool& workers, core::InputSystem& input);
    ~SandboxScene();

    SandboxScene(const SandboxScene&) = delete;
    SandboxScene& operator=(const SandboxScene&) = delete;

    // Whether the free camera obeys the input.
    void SetCameraControl(bool isEnabled) noexcept;
    void ResetCamera();

    // One frame of the game.
    void Update(std::chrono::steady_clock::time_point now);

    // Exactly once per frame of the RenderThread, after Update. extent: empty if the scene is not going to be
    // shown, and then the proxy has no camera.
    void Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy);

private:
    SandboxScene(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers,
                 core::InputSystem& input);

    // Declaration order: each one is destroyed before what it uses.
    std::unique_ptr<core::LooseAssetSource> m_source;
    std::unique_ptr<core::AssetLoader> m_loader;
    std::unique_ptr<engine::GameLoop> m_loop;
    std::unique_ptr<engine::SceneExtractor> m_extractor;
    engine::FreeCameraSystem* m_freeCamera = nullptr; // Owned by the schedule of the loop.
    SceneEntities m_entities;
};

} // namespace reality::sandbox
