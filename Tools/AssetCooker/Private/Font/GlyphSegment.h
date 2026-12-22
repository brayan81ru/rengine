#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::cooker
{

// A piece of the outline of a character. It starts where the previous one of its contour ends, and the first one,
// where the last one ends. In em, with +Y up.
struct GlyphSegment
{
    std::uint32_t controlCount = 0; // 0, a line; 1, a quadratic curve; 2, a cubic one.
    glm::dvec2 control0{0.0};
    glm::dvec2 control1{0.0};
    glm::dvec2 end{0.0};
};

} // namespace reality::cooker
