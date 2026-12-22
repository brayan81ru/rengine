#pragma once

#include <array>
#include <cstdint>

namespace reality::cooker
{

// Interpolation weights, over 64, of BC6H and BC7.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3d11/bc7-format-mode-reference
struct BptcWeights
{
    static constexpr std::array<std::int32_t, 4> kTwoBits = {0, 21, 43, 64};
    static constexpr std::array<std::int32_t, 16> kFourBits = {0, 4, 9, 13, 17, 21, 26, 30,
                                                               34, 38, 43, 47, 51, 55, 60, 64};
};

} // namespace reality::cooker
