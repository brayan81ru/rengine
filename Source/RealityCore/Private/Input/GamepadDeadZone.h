#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::core
{

// Scaled dead zones: 0 inside, and the rest rescaled so that the output starts at 0 at the border
// and still reaches 1. Pure functions, safe from any thread.
//
// Source: J. Sutphin, "Doing Thumbstick Dead Zones Right" (scaled radial dead zone).
struct GamepadDeadZone
{
    // Clamps a configured value to [0, 0.95]; a value that is not a number becomes 0.
    static float Sanitize(float deadZone) noexcept;

    // Keeps the direction. The length of the result is at most 1, even for sticks that report more
    // in the diagonals. deadZone must be sanitized.
    static glm::vec2 ApplyToStick(glm::vec2 value, float deadZone) noexcept;

    // The result is in [0, 1]. deadZone must be sanitized.
    static float ApplyToTrigger(float value, float deadZone) noexcept;
};

} // namespace reality::core
