#pragma once

#include <cstdint>

namespace reality::core
{

// How a curve goes from a key to the next one. The numbers are stored in files: append, never change them.
// The same three modes as glTF: STEP, LINEAR and CUBICSPLINE.
enum class CurveInterpolation : std::uint8_t
{
    Constant = 0, // Keeps the value, and jumps at the next key.
    Linear = 1,
    Cubic = 2, // Hermite, with the tangents of both keys.
};

} // namespace reality::core
