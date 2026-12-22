#pragma once

#include <cstdint>

namespace reality::core
{

// Value of a curve before its first key or after the last one. The numbers are stored in files, and shaders use them
// too: append, never change them. An unknown one, from a file, counts as Clamp.
enum class CurveExtrapolation : std::uint8_t
{
    Clamp = 0, // The value of that key.
    Repeat = 1, // The curve again from the other end. The time of the last key counts as inside.
    Mirror = 2, // As Repeat, with every other repetition backwards.
};

} // namespace reality::core
