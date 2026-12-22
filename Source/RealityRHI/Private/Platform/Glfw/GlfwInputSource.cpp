#include "Platform/Glfw/GlfwInputSource.h"

#include "Platform/Glfw/GlfwInputMapping.h"
#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>

#include <GLFW/glfw3.h>

#include <algorithm>

namespace reality::rhi
{

namespace
{

using core::CursorMode;
using core::InputEvent;
using core::InputEventType;

core::CVar<bool> CVarRawMouseMotion(
    "sys.Input.Mouse.RawMotion", true,
    "Mouse movement without the acceleration of the desktop while the cursor is captured.");

// GLFW_JOYSTICK_1 is 0: slots and joystick identifiers are the same.
static_assert(GLFW_JOYSTICK_1 == 0);
static_assert(core::IInputSource::kMaxGamepads == GLFW_JOYSTICK_LAST + 1);

int ToGlfwCursorMode(CursorMode mode) noexcept
{
    switch (mode)
    {
    case CursorMode::Hidden: return GLFW_CURSOR_HIDDEN;
    case CursorMode::Captured: return GLFW_CURSOR_DISABLED;
    case CursorMode::Normal: break;
    }
    return GLFW_CURSOR_NORMAL;
}

} // namespace

GlfwInputSource::GlfwInputSource(const WindowSystem::Impl& owner) noexcept
    : m_owner(owner)
{
}

std::span<const InputEvent> GlfwInputSource::TakeEvents()
{
    m_owner.AssertOwnerThread();
    if (CVarRawMouseMotion.Get() != m_isRawMotion)
    {
        ApplyRawMotion();
    }

    if (!m_isReporting)
    {
        m_isReporting = true;
        if (m_focused != nullptr)
        {
            Push({.type = InputEventType::FocusGained});
            PushWarp();
        }
    }

    m_delivered.clear();
    m_delivered.swap(m_pending);
    return m_delivered;
}

bool GlfwInputSource::ReadGamepad(std::size_t slot, core::GamepadState& state)
{
    m_owner.AssertOwnerThread();
    state = {};
    GLFWgamepadstate glfwState{};
    if (slot >= kMaxGamepads || glfwGetGamepadState(static_cast<int>(slot), &glfwState) != GLFW_TRUE)
    {
        return false;
    }
    state = GlfwInputMapping::ToGamepadState(glfwState);
    return true;
}

std::string_view GlfwInputSource::GetGamepadName(std::size_t slot) const
{
    m_owner.AssertOwnerThread();
    if (slot >= kMaxGamepads)
    {
        return {};
    }
    const char* const name = glfwGetGamepadName(static_cast<int>(slot));
    return name != nullptr ? std::string_view(name) : std::string_view();
}

void GlfwInputSource::SetCursorMode(CursorMode mode)
{
    m_owner.AssertOwnerThread();
    if (mode == m_cursorMode || mode > CursorMode::Captured)
    {
        return;
    }

    // Only capturing changes what positions mean.
    const bool isWarp = mode == CursorMode::Captured || m_cursorMode == CursorMode::Captured;
    m_cursorMode = mode;
    for (Window::Impl* window : m_windows)
    {
        glfwSetInputMode(window->handle, GLFW_CURSOR, ToGlfwCursorMode(mode));
    }
    if (isWarp)
    {
        PushWarp();
    }
}

void GlfwInputSource::OnWindowOpened(Window::Impl& window)
{
    m_windows.push_back(&window);
    glfwSetInputMode(window.handle, GLFW_CURSOR, ToGlfwCursorMode(m_cursorMode));
    ApplyRawMotion();
}

void GlfwInputSource::OnWindowClosing(Window::Impl& window) noexcept
{
    std::erase(m_windows, &window);
    OnFocus(window, false);
}

void GlfwInputSource::OnFocus(Window::Impl& window, bool isFocused) noexcept
{
    if (isFocused == (m_focused == &window))
    {
        return;
    }

    if (m_focused != nullptr)
    {
        m_focused = nullptr;
        Push({.type = InputEventType::FocusLost});
    }
    if (isFocused)
    {
        m_focused = &window;
        Push({.type = InputEventType::FocusGained});
        PushWarp();
    }
}

void GlfwInputSource::OnKey(int glfwKey, int glfwAction) noexcept
{
    const core::Key key = GlfwInputMapping::ToKey(glfwKey);
    if (key == core::Key::Unknown || glfwAction == GLFW_REPEAT)
    {
        return;
    }
    Push({.type = glfwAction == GLFW_PRESS ? InputEventType::KeyPressed : InputEventType::KeyReleased,
          .key = key});
}

void GlfwInputSource::OnMouseButton(int glfwButton, int glfwAction) noexcept
{
    const auto button = GlfwInputMapping::ToMouseButton(glfwButton);
    if (!button || glfwAction == GLFW_REPEAT)
    {
        return;
    }
    Push({.type = glfwAction == GLFW_PRESS ? InputEventType::MouseButtonPressed
                                           : InputEventType::MouseButtonReleased,
          .mouseButton = *button});
}

void GlfwInputSource::OnText(char32_t codepoint) noexcept
{
    Push({.type = InputEventType::TextEntered, .codepoint = codepoint});
}

void GlfwInputSource::OnScroll(double x, double y) noexcept
{
    Push({.type = InputEventType::MouseScrolled, .vector = {x, y}});
}

void GlfwInputSource::OnMouseMove(Window::Impl& window, double x, double y) noexcept
{
    if (m_focused == &window)
    {
        Push({.type = InputEventType::MouseMoved, .vector = {x, y}});
    }
}

void GlfwInputSource::Push(const InputEvent& event) noexcept
{
    if (!m_isReporting)
    {
        return;
    }
    try
    {
        m_pending.push_back(event);
    }
    catch (...)
    {
        REALITY_LOG(LogRHI, Error, "An input event was lost: out of memory");
    }
}

void GlfwInputSource::PushWarp() noexcept
{
    if (m_focused == nullptr)
    {
        return;
    }
    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(m_focused->handle, &x, &y);
    Push({.type = InputEventType::MouseWarped, .vector = {x, y}});
}

void GlfwInputSource::ApplyRawMotion()
{
    m_isRawMotion = CVarRawMouseMotion.Get();
    if (glfwRawMouseMotionSupported() != GLFW_TRUE)
    {
        return;
    }
    // GLFW only uses it while the cursor is disabled.
    for (Window::Impl* window : m_windows)
    {
        glfwSetInputMode(window->handle, GLFW_RAW_MOUSE_MOTION, m_isRawMotion ? GLFW_TRUE : GLFW_FALSE);
    }
}

} // namespace reality::rhi
