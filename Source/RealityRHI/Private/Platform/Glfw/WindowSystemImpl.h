#pragma once

#include "Platform/Glfw/GlfwClipboard.h"
#include "Platform/Glfw/GlfwCursor.h"
#include "Platform/Glfw/GlfwInputSource.h"

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <span>
#include <thread>
#include <vector>

namespace reality::rhi
{

// State of the GLFW library, which is global to the process: initialized while this object is.
struct WindowSystem::Impl
{
    Impl() = default;
    ~Impl();

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    // false, with the reason logged, if another instance exists or GLFW cannot start.
    bool Initialize(WindowPlatform platform);

    // Called from the C callbacks of GLFW: never throws.
    void PushEvent(WindowId window, WindowEventType type) noexcept;

    std::span<const WindowEvent> PollEvents();

    GlfwInputSource& GetInputSource() noexcept { return m_inputSource; }
    GlfwClipboard& GetClipboard() noexcept { return m_clipboard; }

    GlfwCursor& GetCursor() noexcept { return m_cursor; }

    // Also those being opened, without a native window yet.
    std::span<Window::Impl* const> GetWindows() const noexcept { return m_windows; }

    void Register(Window::Impl& window);
    // Also discards the events of the window that have not been delivered.
    void Unregister(Window::Impl& window) noexcept;

    void AssertOwnerThread() const;

    WindowPlatform platform = WindowPlatform::Native;

private:
    std::thread::id m_ownerThread = std::this_thread::get_id();
    std::vector<Window::Impl*> m_windows;
    // Events go to m_pending; m_delivered backs the span returned by PollEvents, so windows may be
    // opened, changed and destroyed while the caller iterates over it.
    std::vector<WindowEvent> m_pending;
    std::vector<WindowEvent> m_delivered;
    bool m_isInitialized = false;
    GlfwInputSource m_inputSource{*this};
    GlfwClipboard m_clipboard{*this};
    GlfwCursor m_cursor{*this};
};

} // namespace reality::rhi
