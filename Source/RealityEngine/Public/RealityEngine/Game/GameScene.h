#pragma once

#include <RealityEngine/Game/GameSceneStatus.h>
#include <RealityRHI/Platform/Extent2D.h>

#include <chrono>
#include <memory>
#include <string>
#include <string_view>

namespace reality::core
{
class InputSystem;
}

namespace reality::renderer
{
struct SceneProxy;
}

namespace reality::engine
{

class SceneAssets;
class World;
struct SceneData;

// A scene that is being played: its World with its GameLoop, seen with its own camera (SceneCamera). What Player shows and
// what the Play mode of the editor will (Ticket E.15), so that what is tried is what is deployed. The scene that is edited is
// editor::SceneSession, which only differs in that nothing moves and in the camera.
//
// Opening is all or nothing: the new scene is made in a World of its own, which replaces the previous one when it is complete.
//
// Ownership: the application. The SceneAssets and the InputSystem must outlive it.
// Threads: the Game Thread. It never waits for a load.
class GameScene
{
public:
    // input: for the systems of the game.
    GameScene(SceneAssets& assets, core::InputSystem& input);
    ~GameScene(); // Stops the systems.

    GameScene(const GameScene&) = delete;
    GameScene& operator=(const GameScene&) = delete;

    // A cooked scene, by its logical path of identity: ProjectSettings::GetStartupScene. Not empty (asserted).
    void Open(std::string_view scenePath);

    // A scene in memory, such as the one that is being edited (SceneSaver). name: for the errors.
    void Open(SceneData scene, std::string name);

    GameSceneStatus GetStatus() const noexcept;
    const std::string& GetError() const noexcept; // For the user. Empty unless Failed.

    // While it is paused, Update only advances with Step: one fixed frame of seconds. The time in pause is skipped.
    void SetPaused(bool isPaused);
    bool IsPaused() const noexcept;
    void Step(float seconds);

    // Once per frame, after SceneAssets::Update and before Extract: finishes the load and advances the GameLoop.
    void Update(std::chrono::steady_clock::time_point now);

    // Exactly once for each frame of the RenderThread that shows the game, also if extent is empty or nothing is running: see
    // SceneExtractor::Extract, which it calls with the camera of the scene. Without a scene, proxy has no camera.
    void Extract(rhi::Extent2D extent, renderer::SceneProxy& proxy);

    World* GetWorld() noexcept; // nullptr without a scene. Valid until the next Update.

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
