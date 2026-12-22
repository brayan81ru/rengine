#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::core
{

// Sticks are in [-1, 1], with +X to the right and +Y up (away from the player), and rest at 0.
// Triggers are in [0, 1], from released to fully pressed.
//
// Scripts and saved bindings use the values: add new axes only at the end, before Count.
enum class GamepadAxis : std::uint8_t
{
    LeftX = 0,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,

    // Number of values, not an axis.
    Count,
};

inline constexpr std::size_t kGamepadAxisCount = static_cast<std::size_t>(GamepadAxis::Count);

} // namespace reality::core
