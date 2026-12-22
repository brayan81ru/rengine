#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Swapchain/VSyncMode.h>

#include <cstdint>

namespace reality::rhi
{

// What the application and the user want from a swapchain, before knowing what the surface allows.
// A different request is what makes a swapchain be recreated.
struct SwapchainRequest
{
    Extent2D framebufferSize; // In pixels.
    VSyncMode vsync = VSyncMode::On;
    std::uint32_t imageCount = 0;

    friend constexpr bool operator==(const SwapchainRequest&, const SwapchainRequest&) noexcept = default;
};

} // namespace reality::rhi
