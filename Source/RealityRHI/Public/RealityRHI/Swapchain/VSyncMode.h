#pragma once

#include <cstdint>

namespace reality::rhi
{

// How presented frames reach the display. The values are those of the CVar r.Swapchain.VSync: do not
// renumber them. A mode the surface lacks falls back in the order given here; On always exists.
enum class VSyncMode : std::uint8_t
{
    // Lowest latency, with tearing. IMMEDIATE, then MAILBOX, then FIFO.
    Off = 0,
    // One frame per refresh, without tearing. FIFO.
    On = 1,
    // Frames are not limited and only the last one is shown, without tearing. MAILBOX, then FIFO.
    Mailbox = 2,
};

} // namespace reality::rhi
