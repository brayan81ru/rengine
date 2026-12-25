#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The offset of the camera within a pixel, which changes in each frame so that a temporal pass can resolve more detail.
//
// CVar r.TemporalJitter.Samples: the length of the sequence. 0, the default, is no jitter: there is no temporal
// antialiasing yet to resolve it, and without it the image would shake.
//
// Source: Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014: the Halton sequence of bases 2 and 3.
class TemporalJitter
{
public:
    TemporalJitter() = delete;

    // In pixels, within (-0.5, 0.5), for the frame of that number.
    static glm::vec2 Get(std::uint64_t frame) noexcept;
};

} // namespace reality::renderer
