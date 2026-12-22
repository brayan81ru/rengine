#pragma once

#include <cstdint>

namespace reality::rhi
{

// Outcome of Swapchain::BeginFrame and Swapchain::Present. Out of date and suboptimal swapchains are
// not here: Swapchain recreates them by itself.
enum class SwapchainStatus : std::uint8_t
{
    Ready,
    // Nothing to draw to for now: the window is minimized or hidden, or no image was free in time. Not
    // an error. Try again in the next frame; nothing limits the frame rate meanwhile, so the caller
    // must, for example by sleeping.
    Unavailable,
    // The window system invalidated the surface. Final for this Swapchain: destroy it and then create
    // another one for the same window, on the main thread.
    SurfaceLost,
    // The device was lost, or an unexpected error such as running out of memory; the log says which.
    // Final: destroy the Swapchain and the Device.
    DeviceLost,
};

} // namespace reality::rhi
