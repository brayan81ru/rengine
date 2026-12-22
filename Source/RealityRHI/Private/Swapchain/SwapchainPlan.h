#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <optional>

namespace reality::rhi
{

struct SurfaceSupport;
struct SwapchainRequest;

// Parameters to create a swapchain, valid for its surface.
struct SwapchainPlan
{
    // Usage of the back buffers. NVRHI clears textures as a copy destination. Swapchain::Create checks
    // that the surface supports it.
    static constexpr VkImageUsageFlags kUsage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    // Pure function. Nothing if there is no area to present to: the request or the surface is empty,
    // as when minimized.
    // - extent: the one of the surface or, if it has none (0xFFFFFFFF, Wayland), the requested one
    //   clamped to its limits.
    // - imageCount: the requested one clamped to the limits; maxImageCount 0 means no maximum.
    // - presentMode: the first available one in the order of VSyncMode. FIFO always is, even if the
    //   surface does not list it.
    // - compositeAlpha: OPAQUE, INHERIT, or else the lowest supported bit.
    // - preTransform: the current one of the surface.
    static std::optional<SwapchainPlan> Build(const SurfaceSupport& support,
                                              const SwapchainRequest& request) noexcept;

    VkExtent2D extent{};
    std::uint32_t imageCount = 0; // The driver may create more.
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    VkSurfaceTransformFlagBitsKHR preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
};

} // namespace reality::rhi
