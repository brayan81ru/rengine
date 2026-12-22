#pragma once

#include <cstdint>

namespace reality::renderer
{

// TonemapConstants of Shaders/Tonemap/Tonemap.hlsl, push constants. See ViewConstants.
struct TonemapConstants
{
    std::uint32_t mode = 0; // TonemapMode.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

} // namespace reality::renderer
