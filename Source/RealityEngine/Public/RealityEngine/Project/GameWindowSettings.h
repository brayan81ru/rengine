#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Platform/WindowMode.h>

#include <span>
#include <string_view>

namespace reality::engine
{

// The window with which the game starts. CVars, so that a project gives them in its Engine.ini and the panel Project edits
// them; the editor does not use them for its own window. StartupOnly:
// - sys.Game.Window.Width, .Height: screen coordinates, limited to [64, 16384]. Default to 1600 and 900.
// - sys.Game.Window.Fullscreen: defaults to false.
// - sys.Game.Window.Resizable: defaults to true.
struct GameWindowSettings
{
    rhi::Extent2D m_size{1600, 900};
    rhi::WindowMode m_mode = rhi::WindowMode::Windowed;
    bool m_isResizable = true;

    static GameWindowSettings Read(); // Threads: any.

    // The names of the CVars, in the order in which they are shown. Not in the header, so that a program that only edits them
    // also links and registers them.
    static std::span<const std::string_view> GetCVarNames() noexcept;
};

} // namespace reality::engine
