#include "Input/GamepadDeadZone.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace reality::core
{

namespace
{

constexpr float kMaxDeadZone = 0.95f;

// Maps (deadZone, 1] to (0, 1]. value must be greater than deadZone.
float Rescale(float value, float deadZone) noexcept
{
    return std::min((value - deadZone) / (1.0f - deadZone), 1.0f);
}

} // namespace

float GamepadDeadZone::Sanitize(float deadZone) noexcept
{
    return std::isnan(deadZone) ? 0.0f : std::clamp(deadZone, 0.0f, kMaxDeadZone);
}

glm::vec2 GamepadDeadZone::ApplyToStick(glm::vec2 value, float deadZone) noexcept
{
    const float length = glm::length(value);
    // Also rejects a length that is not a number.
    if (!(length > deadZone) || std::isinf(length))
    {
        return glm::vec2(0.0f, 0.0f);
    }
    return value / length * Rescale(length, deadZone);
}

float GamepadDeadZone::ApplyToTrigger(float value, float deadZone) noexcept
{
    return value > deadZone ? Rescale(value, deadZone) : 0.0f;
}

} // namespace reality::core
