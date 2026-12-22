#pragma once

#include <cstdint>

namespace reality::core
{

enum class TweenLoopMode : std::uint8_t
{
    Restart, // Each loop starts again from the beginning.
    PingPong, // Every other loop goes backwards. With an even number of loops it ends where it started.
};

} // namespace reality::core
