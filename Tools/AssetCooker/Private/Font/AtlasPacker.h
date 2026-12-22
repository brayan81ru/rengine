#pragma once

#include <Font/AtlasLayout.h>

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <optional>
#include <span>

namespace reality::cooker
{

// Places rectangles in an atlas by shelves: sorted by height, then by width and by position in the list, so the result
// is the same on every platform. One texel is left free between them, for the bilinear filter.
class AtlasPacker
{
public:
    // The smallest powers of two that are enough, with width equal to height or twice it. Empty result if they do not
    // fit in maxDimension. A size with a zero takes no space.
    static std::optional<AtlasLayout> Pack(std::span<const glm::uvec2> sizes, std::uint32_t maxDimension);
};

} // namespace reality::cooker
