#include "Platform/Glfw/GlfwInputMapping.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstddef>

namespace reality::rhi
{

namespace
{

using core::GamepadAxis;
using core::GamepadButton;
using core::Key;

// The enumerators of the engine follow the order of GLFW, so buttons and axes keep their index.
static_assert(core::kMouseButtonCount == GLFW_MOUSE_BUTTON_LAST + 1);
static_assert(static_cast<int>(core::MouseButton::Right) == GLFW_MOUSE_BUTTON_RIGHT);
static_assert(static_cast<int>(core::MouseButton::Middle) == GLFW_MOUSE_BUTTON_MIDDLE);
static_assert(core::kGamepadButtonCount == GLFW_GAMEPAD_BUTTON_LAST + 1);
static_assert(static_cast<int>(GamepadButton::South) == GLFW_GAMEPAD_BUTTON_A);
static_assert(static_cast<int>(GamepadButton::North) == GLFW_GAMEPAD_BUTTON_Y);
static_assert(static_cast<int>(GamepadButton::Guide) == GLFW_GAMEPAD_BUTTON_GUIDE);
static_assert(static_cast<int>(GamepadButton::DpadUp) == GLFW_GAMEPAD_BUTTON_DPAD_UP);
static_assert(static_cast<int>(GamepadButton::DpadLeft) == GLFW_GAMEPAD_BUTTON_DPAD_LEFT);
static_assert(core::kGamepadAxisCount == GLFW_GAMEPAD_AXIS_LAST + 1);
static_assert(static_cast<int>(GamepadAxis::LeftY) == GLFW_GAMEPAD_AXIS_LEFT_Y);
static_assert(static_cast<int>(GamepadAxis::RightY) == GLFW_GAMEPAD_AXIS_RIGHT_Y);
static_assert(static_cast<int>(GamepadAxis::LeftTrigger) == GLFW_GAMEPAD_AXIS_LEFT_TRIGGER);
static_assert(static_cast<int>(GamepadAxis::RightTrigger) == GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER);

// The key at the same distance from first as glfwKey is from glfwFirst.
constexpr Key Offset(Key first, int glfwKey, int glfwFirst) noexcept
{
    return static_cast<Key>(static_cast<int>(first) + (glfwKey - glfwFirst));
}

static_assert(Offset(Key::A, GLFW_KEY_Z, GLFW_KEY_A) == Key::Z);
static_assert(Offset(Key::Digit0, GLFW_KEY_9, GLFW_KEY_0) == Key::Digit9);
static_assert(Offset(Key::F1, GLFW_KEY_F25, GLFW_KEY_F1) == Key::F25);
static_assert(Offset(Key::Keypad0, GLFW_KEY_KP_9, GLFW_KEY_KP_0) == Key::Keypad9);

} // namespace

core::Key GlfwInputMapping::ToKey(int glfwKey) noexcept
{
    if (glfwKey >= GLFW_KEY_A && glfwKey <= GLFW_KEY_Z)
    {
        return Offset(Key::A, glfwKey, GLFW_KEY_A);
    }
    if (glfwKey >= GLFW_KEY_0 && glfwKey <= GLFW_KEY_9)
    {
        return Offset(Key::Digit0, glfwKey, GLFW_KEY_0);
    }
    if (glfwKey >= GLFW_KEY_F1 && glfwKey <= GLFW_KEY_F25)
    {
        return Offset(Key::F1, glfwKey, GLFW_KEY_F1);
    }
    if (glfwKey >= GLFW_KEY_KP_0 && glfwKey <= GLFW_KEY_KP_9)
    {
        return Offset(Key::Keypad0, glfwKey, GLFW_KEY_KP_0);
    }

    switch (glfwKey)
    {
    case GLFW_KEY_SPACE: return Key::Space;
    case GLFW_KEY_APOSTROPHE: return Key::Apostrophe;
    case GLFW_KEY_COMMA: return Key::Comma;
    case GLFW_KEY_MINUS: return Key::Minus;
    case GLFW_KEY_PERIOD: return Key::Period;
    case GLFW_KEY_SLASH: return Key::Slash;
    case GLFW_KEY_SEMICOLON: return Key::Semicolon;
    case GLFW_KEY_EQUAL: return Key::Equal;
    case GLFW_KEY_LEFT_BRACKET: return Key::LeftBracket;
    case GLFW_KEY_BACKSLASH: return Key::Backslash;
    case GLFW_KEY_RIGHT_BRACKET: return Key::RightBracket;
    case GLFW_KEY_GRAVE_ACCENT: return Key::GraveAccent;
    case GLFW_KEY_WORLD_1: return Key::World1;
    case GLFW_KEY_WORLD_2: return Key::World2;
    case GLFW_KEY_ESCAPE: return Key::Escape;
    case GLFW_KEY_ENTER: return Key::Enter;
    case GLFW_KEY_TAB: return Key::Tab;
    case GLFW_KEY_BACKSPACE: return Key::Backspace;
    case GLFW_KEY_INSERT: return Key::Insert;
    case GLFW_KEY_DELETE: return Key::Delete;
    case GLFW_KEY_RIGHT: return Key::Right;
    case GLFW_KEY_LEFT: return Key::Left;
    case GLFW_KEY_DOWN: return Key::Down;
    case GLFW_KEY_UP: return Key::Up;
    case GLFW_KEY_PAGE_UP: return Key::PageUp;
    case GLFW_KEY_PAGE_DOWN: return Key::PageDown;
    case GLFW_KEY_HOME: return Key::Home;
    case GLFW_KEY_END: return Key::End;
    case GLFW_KEY_CAPS_LOCK: return Key::CapsLock;
    case GLFW_KEY_SCROLL_LOCK: return Key::ScrollLock;
    case GLFW_KEY_NUM_LOCK: return Key::NumLock;
    case GLFW_KEY_PRINT_SCREEN: return Key::PrintScreen;
    case GLFW_KEY_PAUSE: return Key::Pause;
    case GLFW_KEY_KP_DECIMAL: return Key::KeypadDecimal;
    case GLFW_KEY_KP_DIVIDE: return Key::KeypadDivide;
    case GLFW_KEY_KP_MULTIPLY: return Key::KeypadMultiply;
    case GLFW_KEY_KP_SUBTRACT: return Key::KeypadSubtract;
    case GLFW_KEY_KP_ADD: return Key::KeypadAdd;
    case GLFW_KEY_KP_ENTER: return Key::KeypadEnter;
    case GLFW_KEY_KP_EQUAL: return Key::KeypadEqual;
    case GLFW_KEY_LEFT_SHIFT: return Key::LeftShift;
    case GLFW_KEY_LEFT_CONTROL: return Key::LeftControl;
    case GLFW_KEY_LEFT_ALT: return Key::LeftAlt;
    case GLFW_KEY_LEFT_SUPER: return Key::LeftSuper;
    case GLFW_KEY_RIGHT_SHIFT: return Key::RightShift;
    case GLFW_KEY_RIGHT_CONTROL: return Key::RightControl;
    case GLFW_KEY_RIGHT_ALT: return Key::RightAlt;
    case GLFW_KEY_RIGHT_SUPER: return Key::RightSuper;
    case GLFW_KEY_MENU: return Key::Menu;
    default: return Key::Unknown;
    }
}

std::optional<core::MouseButton> GlfwInputMapping::ToMouseButton(int glfwButton) noexcept
{
    if (glfwButton < 0 || glfwButton > GLFW_MOUSE_BUTTON_LAST)
    {
        return std::nullopt;
    }
    return static_cast<core::MouseButton>(glfwButton);
}

core::GamepadState GlfwInputMapping::ToGamepadState(const GLFWgamepadstate& state) noexcept
{
    core::GamepadState result;
    for (std::size_t button = 0; button < core::kGamepadButtonCount; ++button)
    {
        result.buttons[button] = state.buttons[button] == GLFW_PRESS;
    }
    for (std::size_t axis = 0; axis < core::kGamepadAxisCount; ++axis)
    {
        result.axes[axis] = state.axes[axis];
    }

    for (const GamepadAxis axis : {GamepadAxis::LeftY, GamepadAxis::RightY})
    {
        float& value = result.axes[static_cast<std::size_t>(axis)];
        value = -value;
    }
    for (const GamepadAxis axis : {GamepadAxis::LeftTrigger, GamepadAxis::RightTrigger})
    {
        float& value = result.axes[static_cast<std::size_t>(axis)];
        // GLFW reports exactly 0 for an axis the mapping of the pad does not have, which would read as
        // half pressed. No trigger of a real pad converts to exactly 0.
        value = value == 0.0f ? 0.0f : std::clamp((value + 1.0f) * 0.5f, 0.0f, 1.0f);
    }
    return result;
}

} // namespace reality::rhi
