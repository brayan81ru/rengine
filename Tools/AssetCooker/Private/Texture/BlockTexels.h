#pragma once

#include <array>
#include <cstdint>

namespace reality::cooker
{

// The 16 texels of a 4 x 4 block, rows from the top, as RGBA integers: 8 bit values, or the bits of
// half floats for BC6H.
using BlockTexels = std::array<std::array<std::int32_t, 4>, 16>;

} // namespace reality::cooker
