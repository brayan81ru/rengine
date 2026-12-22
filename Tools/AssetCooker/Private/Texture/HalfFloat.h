#pragma once

#include <cstdint>

namespace reality::cooker
{

// IEEE 754 binary16, with integer arithmetic only: the same bits on every platform.
class HalfFloat
{
public:
    static constexpr std::uint16_t kMax = 0x7BFF; // 65504
    static constexpr std::uint16_t kOne = 0x3C00;

    // Rounds to the nearest, ties to even. Larger values give kMax with their sign; NaN gives zero.
    static std::uint16_t FromFloat(float value) noexcept;
    static float ToFloat(std::uint16_t value) noexcept;
};

} // namespace reality::cooker
