#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace reality::cooker
{

// One level ready to be stored: RGBA integers, 8 bit values or bits of half floats.
struct TexelLevel
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::array<std::int32_t, 4>> texels;
};

} // namespace reality::cooker
