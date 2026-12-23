#pragma once

#include <RealityCore/Math/Glm.h>

#include <span>

namespace reality::renderer
{

// The samples of the filters: points of a disc of radius 1, always the same ones for every pixel and every frame. Without
// a rotation by pixel there is no noise, so nothing has to be accumulated with TAA, and the shadow is a function of only
// the point of the world: a camera that moves does not change it.
//
// Source of the spiral: Vogel, "A Better Way to Construct the Sunflower Head", Mathematical Biosciences 44, 1979.
//
// xy: the point. z: its distance to the center. w: 0. Pure functions. Threads: any.
class ShadowSampleDisk
{
public:
    ShadowSampleDisk() = delete;

    // The same area for each sample: the fraction of the samples that are blocked is the one of the disc of the light.
    // Its mean is exactly the center, so that it does not move the shadow. With one sample, the center.
    static void MakeUniform(std::span<glm::vec4> samples) noexcept;

    // More of them near the center, with the radius as the square of the uniform one: the search must find both what
    // touches the surface, in less than a texel, and what is far, in the whole of the disc.
    static void MakeCentered(std::span<glm::vec4> samples) noexcept;
};

} // namespace reality::renderer
