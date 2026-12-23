#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <span>

namespace reality::renderer
{

// The samples of the filters, always the same ones for every pixel and every frame. Without a rotation by pixel there is
// no noise, so nothing has to be accumulated with TAA, and the shadow is a function of only the point of the world: a
// camera that moves does not change it. Shaders/Shadows/ShadowFilter.hlsli reads them.
//
// Pure functions. Threads: any.
class ShadowSampleDisk
{
public:
    ShadowSampleDisk() = delete;

    // xy: the point i of a spiral, at a distance sqrt(i + 0.5) of the center. zw: the sum of the points up to it, itself
    // included.
    //
    // The first N points, divided by sqrt(N), are a disc of radius 1 with the same area for each one, for any N: the
    // fraction of them that is blocked is the one of the disc of the light. So one list has the samples of every radius,
    // and the sums give their mean, which the shader subtracts so that it does not move the shadow. With one sample, the
    // center.
    // Source: Vogel, "A Better Way to Construct the Sunflower Head", Mathematical Biosciences 44, 1979.
    static void MakeSpiral(std::span<glm::vec4> samples) noexcept;

    // xy: texels from the center, up to GetSearchReach(outer). zw: 0. Requires 0 < inner <= narrow <= outer and more than
    // 2 * kRingSamples.
    // - The first kRingSamples are an octagon around the disc of radius narrow: a straight edge that touches that disc
    //   has at least one of them behind it, so no penumbra of something large starts with a step. They are enough where
    //   there is nothing high.
    // - The next kRingSamples, the same around the disc of radius outer.
    // - The others are between inner and outer, as many for each time that the distance doubles: what is near casts a
    //   narrow penumbra and what is far a wide one, and the search must find both.
    static void MakeSearch(std::span<glm::vec4> samples, float inner, float narrow, float outer) noexcept;

    static constexpr std::size_t kRingSamples = 8;

    // The distance of the farthest one to the center.
    static float GetSearchReach(float outer) noexcept;
};

} // namespace reality::renderer
