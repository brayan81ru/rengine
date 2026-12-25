#pragma once

#include <RealityEngine/Application/IApplicationClient.h>

#include <memory>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
struct GameContent;
}

namespace reality::engine
{
class ApplicationHost;
class GameScene;
class SceneAssets;
}

namespace reality::player
{

// The deployed game: the startup scene of a core::GameContent, with its cooked assets and its own camera, in the whole window.
// It has neither Dear ImGui nor anything of the editor, and does not know whether it runs a project or a deployed game.
//
// The main function, before this: GameContentCommandLine, except in Shipping; GameContentLocator; ConfigSession with the files
// of the game; and ApplicationHost with engine::GameWindowSettings and the name of the project as title.
//
// CVars of the main function, for unattended runs, besides those of engine::ImageCapture:
// - sys.Player.ExitAfterFrames: quits after that many frames. 0: never.
// - sys.Player.RequireScene: fails if no frame showed the scene.
// - sys.Player.PipelineCacheDirectory: instead of the data folder of the user. DevelopmentOnly.
//
// Ownership: the main function, between the ApplicationHost, which must outlive it, and its Run. Threads: the Game Thread.
class PlayerApplication final : public engine::IApplicationClient
{
public:
    // nullptr, with the reason logged, without cooked assets or without sys.Project.StartupScene.
    static std::unique_ptr<PlayerApplication> Create(engine::ApplicationHost& host, core::CVarRegistry& cvars,
                                                     const core::GameContent& content);
    ~PlayerApplication() override;

    engine::LoadProgress GetLoadProgress() const override; // The scene and what it draws.
    // false when the window is closed, or if the startup scene cannot be opened: see HasFailed.
    bool Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy) override;

    bool HasFailed() const noexcept { return m_hasFailed; } // With the reason logged.

private:
    PlayerApplication(engine::ApplicationHost& host, core::CVarRegistry& cvars) noexcept;

    engine::ApplicationHost& m_host;
    core::CVarRegistry& m_cvars;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<core::InputSystem> m_input;
    std::unique_ptr<engine::SceneAssets> m_assets;
    std::unique_ptr<engine::GameScene> m_scene;
    bool m_hasFailed = false;
};

} // namespace reality::player
