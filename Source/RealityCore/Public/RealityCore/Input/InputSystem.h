#pragma once

#include <RealityCore/Input/ButtonStates.h>
#include <RealityCore/Input/CursorMode.h>
#include <RealityCore/Input/GamepadAxis.h>
#include <RealityCore/Input/GamepadButton.h>
#include <RealityCore/Input/IInputSource.h>
#include <RealityCore/Input/InputEvent.h>
#include <RealityCore/Input/Key.h>
#include <RealityCore/Input/MouseButton.h>
#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace reality::core
{

// Keyboard, mouse and gamepads as games query them: a state that only changes in Update.
//
// Frame: the application pumps the window system, calls Update once and then runs the logic.
//   windowSystem.PollEvents();
//   input.Update();
// "Pressed", "Released", "Connected", deltas and text describe what happened between the last two
// calls to Update and last exactly one frame. Logic with a fixed step may run zero or several times
// per frame: it must collect them once per frame instead of querying them in every step.
//
// Focus: when the application loses it, the keys and mouse buttons that were down are released, and
// WasReleased reports them; those still held when it comes back must be pressed again. Gamepads
// read as at rest while there is no focus, still connected, unless
// "sys.Input.Gamepad.ReadWithoutFocus" is true (default: false).
//
// Dead zones, as a fraction of the range, are CVars read in every Update and clamped to [0, 0.95]:
//   "sys.Input.Gamepad.LeftStickDeadZone"   0.24
//   "sys.Input.Gamepad.RightStickDeadZone"  0.265
//   "sys.Input.Gamepad.TriggerDeadZone"     0.12
// They are the ones XInput recommends. What remains is rescaled to cover the whole range, and the
// ones of the sticks are radial.
//
// Queries never fail: a value outside an enum, or a gamepad slot that is empty or out of range,
// reads as released, 0 or empty. This makes them safe to expose to scripts.
//
// Ownership: the application owns it and passes it by reference.
// Lifetime: the source must outlive it. Only one per source, since it consumes the events.
// Threads: belongs to the Game Thread. Workers may use the const members only in tasks that finish
// before the next Update.
class InputSystem
{
public:
    static constexpr std::size_t kMaxGamepads = IInputSource::kMaxGamepads;

    // Does not read the source: everything is released and disconnected until the first Update.
    explicit InputSystem(IInputSource& source) noexcept;

    InputSystem(const InputSystem&) = delete;
    InputSystem& operator=(const InputSystem&) = delete;

    // Starts a new frame of input. Does not allocate once its buffers have grown, except when a
    // gamepad is connected.
    void Update();

    bool HasFocus() const noexcept { return m_hasFocus; }

    // Keyboard.
    bool IsKeyDown(Key key) const noexcept { return m_keys.IsDown(key); }
    bool WasKeyPressed(Key key) const noexcept { return m_keys.WasPressed(key); }
    bool WasKeyReleased(Key key) const noexcept { return m_keys.WasReleased(key); }

    // What the user typed in this frame, with the keyboard layout applied. Valid until the next
    // Update. Editing keys such as Enter and Backspace are not text.
    std::u32string_view GetText() const noexcept { return m_text; }

    // Mouse.
    bool IsMouseButtonDown(MouseButton button) const noexcept { return m_mouseButtons.IsDown(button); }
    bool WasMouseButtonPressed(MouseButton button) const noexcept { return m_mouseButtons.WasPressed(button); }
    bool WasMouseButtonReleased(MouseButton button) const noexcept { return m_mouseButtons.WasReleased(button); }

    // Last position in the focused window, in screen coordinates: origin at the top left corner,
    // +Y down. Meaningless while the cursor is captured.
    glm::vec2 GetMousePosition() const noexcept { return glm::vec2(m_mousePosition); }

    // Movement in this frame, +Y down. It is a distance, not a speed: do not multiply it by the
    // frame time.
    glm::vec2 GetMouseDelta() const noexcept { return glm::vec2(m_mouseDelta); }

    // Steps of the wheel in this frame. +Y is away from the user.
    glm::vec2 GetScrollDelta() const noexcept { return glm::vec2(m_scrollDelta); }

    // The mode requested last. Applied at once by the source, and kept across focus changes.
    // Setting a value outside the enum has no effect.
    CursorMode GetCursorMode() const noexcept { return m_cursorMode; }
    void SetCursorMode(CursorMode mode);

    // Gamepads. The slot identifies the gamepad while it is connected.
    bool IsGamepadConnected(std::size_t slot) const noexcept;
    // A gamepad present in the first Update is reported as connected in it.
    bool WasGamepadConnected(std::size_t slot) const noexcept;
    // Its buttons are released in the same frame, and WasReleased reports them.
    bool WasGamepadDisconnected(std::size_t slot) const noexcept;
    // UTF-8. Valid until the next Update.
    std::string_view GetGamepadName(std::size_t slot) const noexcept;

    bool IsGamepadButtonDown(std::size_t slot, GamepadButton button) const noexcept;
    bool WasGamepadButtonPressed(std::size_t slot, GamepadButton button) const noexcept;
    bool WasGamepadButtonReleased(std::size_t slot, GamepadButton button) const noexcept;

    // With dead zones applied, in the ranges documented in GamepadAxis.
    float GetGamepadAxis(std::size_t slot, GamepadAxis axis) const noexcept;

private:
    struct Gamepad
    {
        ButtonStates<GamepadButton, kGamepadButtonCount> buttons;
        std::array<float, kGamepadAxisCount> axes{};
        std::string name;
        bool isConnected = false;
        // Differs from isConnected only in the frame of a connection or disconnection.
        bool wasConnectedBefore = false;
    };

    void ProcessEvent(const InputEvent& event);
    void UpdateGamepad(std::size_t slot);

    IInputSource& m_source;
    ButtonStates<Key, kKeyCount> m_keys;
    ButtonStates<MouseButton, kMouseButtonCount> m_mouseButtons;
    std::array<Gamepad, kMaxGamepads> m_gamepads;
    std::u32string m_text;
    glm::dvec2 m_mousePosition{0.0, 0.0};
    glm::dvec2 m_mouseDelta{0.0, 0.0};
    glm::dvec2 m_scrollDelta{0.0, 0.0};
    CursorMode m_cursorMode = CursorMode::Normal;
    bool m_hasFocus = false;
};

} // namespace reality::core
