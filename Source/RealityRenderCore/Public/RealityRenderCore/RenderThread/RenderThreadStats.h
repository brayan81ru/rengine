#pragma once

#include <cstdint>

namespace reality::rendercore
{

struct RenderThreadStats
{
    std::uint64_t submittedFrames = 0; // Calls to EndFrame.
    std::uint64_t completedFrames = 0; // Those the Render Thread has finished.
    double lastWaitMilliseconds = 0.0; // How long the last BeginFrame blocked the Game Thread.
};

} // namespace reality::rendercore
