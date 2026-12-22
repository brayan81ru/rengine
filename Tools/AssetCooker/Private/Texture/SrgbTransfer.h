#pragma once

#include <cstdint>

namespace reality::cooker
{

// The sRGB transfer function (IEC 61966-2-1) without std::pow, whose rounding differs between
// platforms: the fifth root of the 2.4 exponent is found with Newton's method.
class SrgbTransfer
{
public:
    static float ToLinear(float encoded) noexcept; // [0, 1]
    // The 8 bit code nearest to a linear value.
    static std::uint8_t Encode(float linear) noexcept;
};

} // namespace reality::cooker
