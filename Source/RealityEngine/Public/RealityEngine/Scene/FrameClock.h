#pragma once

#include <RealityEngine/Scene/FrameTime.h>

#include <chrono>

namespace reality::engine
{

// Turns the instants of the frames into FrameTimes. It does not read the clock, so tests give the time they want.
//
// CVars, read by every Tick:
// - sys.Time.MaxDelta: seconds; longer frames, such as while the window is dragged or in a debugger, count as
//   this. Defaults to 0.1. Negative values count as 0.
// - sys.Time.Scale: speed of the game. Defaults to 1. 0 pauses it. Negative values count as 0.
//
// Threads: the Game Thread.
class FrameClock
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    // now: not before the one of the previous call; if it is, the frame lasts 0.
    FrameTime Tick(TimePoint now);

    // The next frame lasts 0, such as after loading a scene. The number and the elapsed time go on.
    void Skip() noexcept { m_hasPrevious = false; }

private:
    TimePoint m_previous;
    FrameTime m_time;
    bool m_hasPrevious = false;
};

} // namespace reality::engine
