#pragma once

#include <cstdint>

namespace reality::renderer
{

// Where the center of a cascade is, in steps of CascadeLayout::kSnapTexels texels from the origin of the world, along the
// axes of LightBasis. Integers: a cascade that comes back to a place has exactly the same texels, and there is nothing
// that accumulates error.
struct CascadePlacement
{
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t z = 0;

    bool operator==(const CascadePlacement&) const = default;
};

} // namespace reality::renderer
