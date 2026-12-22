#pragma once

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <RealityCore/Input/IInputSource.h>

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace reality::rhi
{

// Input of every window of a WindowSystem, and of the gamepads GLFW knows.
//
// Ownership: a member of WindowSystem::Impl. It is destroyed after glfwTerminate, so its destructor
// must not call GLFW.
// Threads: main thread only. The owner asserts it in TakeEvents, ReadGamepad, GetGamepadName and
// SetCursorMode.
//
// The On* members are called from the C callbacks of the windows, which GLFW may run outside
// PollEvents (for example, while changing the window mode). They only queue, and never throw: an
// event lost because of the lack of memory is logged. They queue nothing until the first TakeEvents,
// so that applications without an InputSystem do not accumulate events; the focus is always tracked.
//
// The CVar "sys.Input.Mouse.RawMotion" (default: true), defined in the .cpp, asks for movement
// without the acceleration of the desktop while the cursor is captured. It is applied in TakeEvents
// and to new windows, and ignored where glfwRawMouseMotionSupported says so.
class GlfwInputSource final : public core::IInputSource
{
public:
    explicit GlfwInputSource(const WindowSystem::Impl& owner) noexcept;

    GlfwInputSource(const GlfwInputSource&) = delete;
    GlfwInputSource& operator=(const GlfwInputSource&) = delete;

    std::span<const core::InputEvent> TakeEvents() override;
    bool ReadGamepad(std::size_t slot, core::GamepadState& state) override;
    std::string_view GetGamepadName(std::size_t slot) const override;
    void SetCursorMode(core::CursorMode mode) override;

    // The native window exists and is not shown yet. Applies the cursor mode and raw motion to it.
    void OnWindowOpened(Window::Impl& window);
    // Before the native window is destroyed, since GLFW does not report the focus it had. Queues
    // FocusLost if it had it. No effect if the window was never opened.
    void OnWindowClosing(Window::Impl& window) noexcept;

    // Queues FocusLost, or FocusGained and MouseWarped. If another window still had the focus, its
    // loss is queued first; the loss of a window that does not have it is ignored.
    void OnFocus(Window::Impl& window, bool isFocused) noexcept;

    // With the values of GLFW. GLFW_REPEAT and unknown keys and buttons are ignored.
    void OnKey(int glfwKey, int glfwAction) noexcept;
    void OnMouseButton(int glfwButton, int glfwAction) noexcept;
    void OnText(char32_t codepoint) noexcept;
    void OnScroll(double x, double y) noexcept;
    // Ignored unless the window has the focus: positions of different windows cannot be compared.
    void OnMouseMove(Window::Impl& window, double x, double y) noexcept;

private:
    void Push(const core::InputEvent& event) noexcept;
    // Queues MouseWarped with the current position in the focused window, if any.
    void PushWarp() noexcept;
    void ApplyRawMotion();

    const WindowSystem::Impl& m_owner;
    std::vector<Window::Impl*> m_windows;
    Window::Impl* m_focused = nullptr;
    // Swapped by TakeEvents, like the events of WindowSystem.
    std::vector<core::InputEvent> m_pending;
    std::vector<core::InputEvent> m_delivered;
    core::CursorMode m_cursorMode = core::CursorMode::Normal;
    bool m_isRawMotion = false;
    bool m_isReporting = false;
};

} // namespace reality::rhi
