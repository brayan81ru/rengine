#pragma once

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// An image read from a file, rows from the top, four floats per pixel.
struct DecodedImage
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // RGBA. Integer sources keep their encoding, scaled to [0, 1]; floating point ones are linear.
    std::vector<float> rgba;
    bool isFloat = false; // HDR: linear values that may exceed 1.
    bool isGray = false; // The file has a single color channel, repeated in R, G and B.
};

} // namespace reality::cooker
