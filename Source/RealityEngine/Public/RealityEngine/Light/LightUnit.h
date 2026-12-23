#pragma once

#include <cstdint>

namespace reality::engine
{

// The photometric unit of the intensity of a point or a spot light.
enum class LightUnit : std::uint8_t
{
    Lumen,   // Luminous power: what the lamp emits in all directions, as on its box.
    Candela, // Luminous intensity in the direction of the light.
};

} // namespace reality::engine
