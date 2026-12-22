#include <RealityCore/Input/InputSystem.h>

#include "Input/GamepadDeadZone.h"

#include <RealityCore/CVar/CVar.h>

namespace reality::core
{

namespace
{

// The dead zones are the ones XInput recommends, as fractions of the range of each axis.
CVar<float> CVarLeftStickDeadZone("sys.Input.Gamepad.LeftStickDeadZone", 0.24f,
                                  "Radial dead zone of the left stick, in [0, 0.95].");
CVar<float> CVarRightStickDeadZone("sys.Input.Gamepad.RightStickDeadZone", 0.265f,
                                   "Radial dead zone of the right stick, in [0, 0.95].");
CVar<float> CVarTriggerDeadZone("sys.Input.Gamepad.TriggerDeadZone", 0.12f,
                                "Dead zone of the triggers, in [0, 0.95].");
CVar<bool> CVarReadWithoutFocus("sys.Input.Gamepad.ReadWithoutFocus", false,
                                "Read gamepads while the application does not have the focus.");

constexpr std::size_t ToIndex(GamepadAxis axis) noexcept
{
    return static_cast<std::size_t>(axis);
}

void ApplyDeadZones(std::array<float, kGamepadAxisCount>& axes)
{
    const auto applyToStick = [&axes](GamepadAxis x, GamepadAxis y, float deadZone)
    {
        const glm::vec2 value = GamepadDeadZone::ApplyToStick(
            glm::vec2(axes[ToIndex(x)], axes[ToIndex(y)]), GamepadDeadZone::Sanitize(deadZone));
        axes[ToIndex(x)] = value.x;
        axes[ToIndex(y)] = value.y;
    };
    applyToStick(GamepadAxis::LeftX, GamepadAxis::LeftY, CVarLeftStickDeadZone.Get());
    applyToStick(GamepadAxis::RightX, GamepadAxis::RightY, CVarRightStickDeadZone.Get());

    const float triggerDeadZone = GamepadDeadZone::Sanitize(CVarTriggerDeadZone.Get());
    for (const GamepadAxis trigger : {GamepadAxis::LeftTrigger, GamepadAxis::RightTrigger})
    {
        float& value = axes[ToIndex(trigger)];
        value = GamepadDeadZone::ApplyToTrigger(value, triggerDeadZone);
    }
}

} // namespace

InputSystem::InputSystem(IInputSource& source) noexcept
    : m_source(source)
{
}

void InputSystem::Update()
{
    m_keys.BeginFrame();
    m_mouseButtons.BeginFrame();
    m_text.clear();
    m_mouseDelta = glm::dvec2(0.0, 0.0);
    m_scrollDelta = glm::dvec2(0.0, 0.0);

    for (const InputEvent& event : m_source.TakeEvents())
    {
        ProcessEvent(event);
    }
    // After the events, so that the focus of this frame applies to them.
    for (std::size_t slot = 0; slot < kMaxGamepads; ++slot)
    {
        UpdateGamepad(slot);
    }
}

void InputSystem::ProcessEvent(const InputEvent& event)
{
    switch (event.type)
    {
    case InputEventType::FocusGained:
        m_hasFocus = true;
        break;
    case InputEventType::FocusLost:
        m_hasFocus = false;
        m_keys.ReleaseAll();
        m_mouseButtons.ReleaseAll();
        break;
    case InputEventType::KeyPressed:
        if (event.key != Key::Unknown)
        {
            m_keys.Press(event.key);
        }
        break;
    case InputEventType::KeyReleased:
        m_keys.Release(event.key);
        break;
    case InputEventType::TextEntered:
        m_text.push_back(event.codepoint);
        break;
    case InputEventType::MouseButtonPressed:
        m_mouseButtons.Press(event.mouseButton);
        break;
    case InputEventType::MouseButtonReleased:
        m_mouseButtons.Release(event.mouseButton);
        break;
    case InputEventType::MouseMoved:
        m_mouseDelta += event.vector - m_mousePosition;
        m_mousePosition = event.vector;
        break;
    case InputEventType::MouseWarped:
        m_mousePosition = event.vector;
        break;
    case InputEventType::MouseScrolled:
        m_scrollDelta += event.vector;
        break;
    }
}

void InputSystem::UpdateGamepad(std::size_t slot)
{
    Gamepad& gamepad = m_gamepads[slot];
    gamepad.wasConnectedBefore = gamepad.isConnected;
    gamepad.buttons.BeginFrame();

    GamepadState state;
    gamepad.isConnected = m_source.ReadGamepad(slot, state);
    if (!gamepad.isConnected)
    {
        gamepad.buttons.ReleaseAll();
        gamepad.axes = {};
        gamepad.name.clear();
        return;
    }
    if (!gamepad.wasConnectedBefore)
    {
        gamepad.name = m_source.GetGamepadName(slot);
    }
    if (!m_hasFocus && !CVarReadWithoutFocus.Get())
    {
        state = {};
    }

    gamepad.buttons.SetAll(state.buttons);
    gamepad.axes = state.axes;
    ApplyDeadZones(gamepad.axes);
}

void InputSystem::SetCursorMode(CursorMode mode)
{
    if (mode > CursorMode::Captured)
    {
        return;
    }
    m_cursorMode = mode;
    m_source.SetCursorMode(mode);
}

bool InputSystem::IsGamepadConnected(std::size_t slot) const noexcept
{
    return slot < kMaxGamepads && m_gamepads[slot].isConnected;
}

bool InputSystem::WasGamepadConnected(std::size_t slot) const noexcept
{
    return IsGamepadConnected(slot) && !m_gamepads[slot].wasConnectedBefore;
}

bool InputSystem::WasGamepadDisconnected(std::size_t slot) const noexcept
{
    return slot < kMaxGamepads && !m_gamepads[slot].isConnected && m_gamepads[slot].wasConnectedBefore;
}

std::string_view InputSystem::GetGamepadName(std::size_t slot) const noexcept
{
    return slot < kMaxGamepads ? std::string_view(m_gamepads[slot].name) : std::string_view();
}

bool InputSystem::IsGamepadButtonDown(std::size_t slot, GamepadButton button) const noexcept
{
    return slot < kMaxGamepads && m_gamepads[slot].buttons.IsDown(button);
}

bool InputSystem::WasGamepadButtonPressed(std::size_t slot, GamepadButton button) const noexcept
{
    return slot < kMaxGamepads && m_gamepads[slot].buttons.WasPressed(button);
}

bool InputSystem::WasGamepadButtonReleased(std::size_t slot, GamepadButton button) const noexcept
{
    return slot < kMaxGamepads && m_gamepads[slot].buttons.WasReleased(button);
}

float InputSystem::GetGamepadAxis(std::size_t slot, GamepadAxis axis) const noexcept
{
    const std::size_t index = ToIndex(axis);
    return slot < kMaxGamepads && index < kGamepadAxisCount ? m_gamepads[slot].axes[index] : 0.0f;
}

} // namespace reality::core
