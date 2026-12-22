#pragma once

#include <RealityCore/Input/GamepadAxis.h>
#include <RealityCore/Input/GamepadButton.h>

#include <array>
#include <bitset>

namespace reality::core
{

// What a gamepad reads at one moment, as an IInputSource reports it: no dead zones applied. Both
// arrays are indexed by the value of the enumerator. The default value is a gamepad at rest.
struct GamepadState
{
    std::bitset<kGamepadButtonCount> buttons;
    // In the ranges and directions documented in GamepadAxis.
    std::array<float, kGamepadAxisCount> axes{};
};

} // namespace reality::core
