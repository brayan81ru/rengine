#pragma once

#include "SelectionLabel.h"

#include <RealityEngine/Console/Console.h>
#include <RealityEngine/Console/ConsoleView.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityEngine/Stats/StatsOverlay.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace reality::core
{
class CVarRegistry;
class IClipboard;
class IInputSource;
} // namespace reality::core

namespace reality::engine
{
class FrameStatsExchange;
class ImGuiSession;
struct ImGuiFrameDesc;
} // namespace reality::engine

namespace reality::renderer
{
struct CameraProxy;
struct ImGuiProxy;
} // namespace reality::renderer

namespace reality::sandbox
{

// The tools of the demo, on Dear ImGui: the console, the statistics and the debug text. Without it, when
// sys.ImGui.Enabled is false, it does nothing.
//
// CVars, read once, for unattended runs: sys.Sandbox.Console.Open opens the console at the start, and
// sys.Sandbox.Console.Exec is run as lines of the console, separated by ';', one every 30 frames.
//
// Lifetime: the source and the clipboard must outlive it, and it must outlive the InputSystem that uses
// GetInputSource.
// Threads: the Game Thread.
class SandboxTools
{
public:
    SandboxTools(core::CVarRegistry& registry, core::IInputSource& source, core::IClipboard& clipboard);
    ~SandboxTools();

    SandboxTools(const SandboxTools&) = delete;
    SandboxTools& operator=(const SandboxTools&) = delete;

    // For the InputSystem of the game.
    core::IInputSource& GetInputSource() noexcept;

    // To add those of the application, which must be valid while BeginFrame is called.
    engine::ConsoleCommands& GetCommands() noexcept { return m_console.GetCommands(); }

    bool IsConsoleOpen() const noexcept { return m_consoleView.IsOpen(); }

    // Once per frame, after InputSystem::Update: the console runs its commands here.
    void BeginFrame(const engine::ImGuiFrameDesc& desc);

    // Once for each BeginFrame. camera: of the proxy of this frame, or nullptr. seconds: of the frame.
    void EndFrame(const engine::FrameStatsExchange& exchange, float seconds, const renderer::CameraProxy* camera,
                  const std::optional<SelectionLabel>& label, renderer::ImGuiProxy& proxy);

private:
    core::IInputSource& m_source;
    std::unique_ptr<engine::ImGuiSession> m_imgui; // Null if it is disabled.
    engine::Console m_console;
    engine::ConsoleView m_consoleView{m_console};
    engine::StatsOverlay m_overlay;
    engine::FrameStats m_stats; // Kept to reuse its memory.
    std::string m_pending; // What is left of sys.Sandbox.Console.Exec.
    std::uint32_t m_frames = 0; // Until the next one of them.
};

} // namespace reality::sandbox
