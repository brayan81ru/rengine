#pragma once

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// One level of a texture in the space where it is filtered: linear color, data or normal vectors.
struct MipImage
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<float> rgba;
};

} // namespace reality::cooker
