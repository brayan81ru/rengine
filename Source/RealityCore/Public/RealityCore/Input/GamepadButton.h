#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::core
{

// Buttons of the standard gamepad, with Xbox names. The face buttons are identified by position:
// South is A on Xbox and Cross on PlayStation. Triggers are axes: see GamepadAxis.
//
// Scripts and saved bindings use the values: add new buttons only at the end, before Count.
enum class GamepadButton : std::uint8_t
{
    South = 0,
    East,
    West,
    North,
    LeftBumper,
    RightBumper,
    Back,
    Start,
    // Often reserved by the operating system, in which case it is never reported.
    Guide,
    LeftStick,
    RightStick,
    DpadUp,
    DpadRight,
    DpadDown,
    DpadLeft,

    // Number of values, not a button.
    Count,
};

inline constexpr std::size_t kGamepadButtonCount = static_cast<std::size_t>(GamepadButton::Count);

} // namespace reality::core
