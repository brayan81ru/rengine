#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace reality::sandbox
{

// Images generated in code, so that the demo needs no assets yet.
class ProceduralTexture
{
public:
    using Texel = std::array<std::uint8_t, 4>; // RGBA in sRGB.

    static constexpr std::uint32_t kPatternCount = 6;

    // size * size texels, row by row. The pattern repeats every kPatternCount numbers and the color
    // does not, so every number gives a different image. size must not be zero.
    static std::vector<Texel> Generate(std::uint32_t number, std::uint32_t size);
};

} // namespace reality::sandbox
