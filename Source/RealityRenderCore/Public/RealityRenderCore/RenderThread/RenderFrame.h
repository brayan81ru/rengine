#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A frame that the Game Thread hands over to the Render Thread. Given by RenderThread::BeginFrame.
struct RenderFrame
{
    static constexpr std::uint32_t kMaxSlots = 3;

    std::uint64_t number = 0; // Starts at 1 and never repeats. 0: none.

    // In [0, kMaxSlots): which copy of the data shared by both threads belongs to this frame, see ProxyBuffer.
    // Not the one of rhi::FramesInFlight, which is for what the GPU uses: this slot is free again as soon as
    // the Render Thread has recorded the frame.
    std::uint32_t slot = 0;
};

} // namespace reality::rendercore
