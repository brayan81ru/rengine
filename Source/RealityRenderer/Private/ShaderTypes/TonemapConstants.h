#pragma once

#include <cstdint>

namespace reality::renderer
{

// TonemapConstants of Shaders/Tonemap/Tonemap.hlsl, push constants. See ViewConstants.
struct TonemapConstants
{
    std::uint32_t mode = 0; // TonemapMode.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
    float ditherSize = 0.0f; // A code of the output, of a range of 1. 0: no dithering.
};

} // namespace reality::renderer
