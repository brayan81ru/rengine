#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Platform/WindowMode.h>

#include <string>

namespace reality::rhi
{

// Initial state of a window. Only read during WindowSystem::OpenWindow.
struct WindowDesc
{
    std::string title; // UTF-8.

    // Client area in screen coordinates, not pixels. Must not be empty. With WindowMode::Fullscreen
    // it is the size used when returning to windowed mode.
    Extent2D size{1280, 720};

    WindowMode mode = WindowMode::Windowed;

    // Whether the user can resize it. SetSize and SetMode work in any case.
    bool resizable = true;

    // false: stays hidden until Window::Show, normally once the first frame is ready. Fullscreen
    // windows are always visible.
    bool visible = true;
};

} // namespace reality::rhi
