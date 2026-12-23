#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// Where the center of a cascade is, in steps of CascadeLayout::kSnapTexels texels from an anchor, along the axes of
// LightBasis. Integers: a cascade that comes back to a place has exactly the same texels, and there is nothing that
// accumulates error.
struct CascadePlacement
{
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t z = 0;
    // World space. The texels are fixed to it, and turn around it when the light does: with the origin of the world, far
    // from it, 0.01 degrees would move them many texels. It only changes with the light, see CascadeCache.
    glm::dvec3 anchor{0.0};

    bool operator==(const CascadePlacement&) const = default;
};

} // namespace reality::renderer
