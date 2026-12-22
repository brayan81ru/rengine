#pragma once

#include <cstdint>

namespace reality::engine
{

// Time of a frame of the game, the same for all its systems. Given by FrameClock.
struct FrameTime
{
    std::uint64_t number = 0; // Starts at 1. Not the one of rendercore::RenderFrame.

    // Seconds since the previous frame, scaled by sys.Time.Scale. For the game. 0 in the first frame.
    float delta = 0.0f;

    // The same without the scale. For what goes on while the game is paused, such as a free camera.
    float unscaledDelta = 0.0f;

    // Sum of all the deltas, in double so that it does not lose precision after hours.
    double elapsed = 0.0;
};

} // namespace reality::engine
