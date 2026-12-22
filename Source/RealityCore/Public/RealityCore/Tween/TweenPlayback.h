#pragma once

#include <RealityCore/Tween/TweenLoopMode.h>

#include <cstdint>
#include <functional>

namespace reality::core
{

// How a TweenPlayer plays a sequence.
struct TweenPlayback
{
    static constexpr std::uint32_t kInfiniteLoops = 0;

    double m_delay = 0.0; // Seconds before the first loop. Not affected by the speed.
    double m_speed = 1.0; // Greater than 0.
    std::uint32_t m_loopCount = 1; // Infinite loops need a sequence with a duration greater than 0.
    TweenLoopMode m_loopMode = TweenLoopMode::Restart;
    std::function<void()> m_onComplete = {}; // Once, after the last loop. Not if it is cancelled.
};

} // namespace reality::core
