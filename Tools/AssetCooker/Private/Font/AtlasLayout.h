#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// Where each rectangle of an atlas goes. See AtlasPacker.
struct AtlasLayout
{
    std::uint32_t width = 0; // Texels.
    std::uint32_t height = 0;
    std::vector<glm::uvec2> positions; // Top left corners, in the order of the sizes. Zero for the empty ones.
};

} // namespace reality::cooker
