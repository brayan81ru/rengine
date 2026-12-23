#pragma once

#include <Meshlet/Sphere.h>

#include <span>

namespace reality::cooker
{

class SphereBounds
{
public:
    SphereBounds() = delete;

    // The smallest radius, rounded up, with which a sphere at this center contains all of these. A point is a sphere of
    // radius zero. Computed in double, so that the containment holds for the stored floats.
    static float RadiusAround(const float (&center)[3], std::span<const Sphere> spheres) noexcept;

    // A sphere that contains all of them, not empty. One sphere gives itself, bit by bit.
    static Sphere Enclose(std::span<const Sphere> spheres);
};

} // namespace reality::cooker
