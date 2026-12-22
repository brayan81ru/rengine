#include "Swapchain/SwapchainPlan.h"

#include "Swapchain/SurfaceSupport.h"
#include "Swapchain/SwapchainRequest.h"

#include <algorithm>
#include <initializer_list>
#include <limits>

namespace reality::rhi
{

namespace
{

// The surface takes whatever size the swapchain has.
constexpr std::uint32_t kUndefinedExtent = 0xFFFFFFFF;

VkPresentModeKHR SelectPresentMode(const SurfaceSupport& support, VSyncMode vsync) noexcept
{
    const auto has = [&](VkPresentModeKHR mode)
    {
        return std::find(support.presentModes.begin(), support.presentModes.end(), mode) !=
               support.presentModes.end();
    };
    if (vsync == VSyncMode::Off && has(VK_PRESENT_MODE_IMMEDIATE_KHR))
    {
        return VK_PRESENT_MODE_IMMEDIATE_KHR;
    }
    if (vsync != VSyncMode::On && has(VK_PRESENT_MODE_MAILBOX_KHR))
    {
        return VK_PRESENT_MODE_MAILBOX_KHR;
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

VkCompositeAlphaFlagBitsKHR SelectCompositeAlpha(VkCompositeAlphaFlagsKHR supported) noexcept
{
    for (VkCompositeAlphaFlagBitsKHR bit :
         {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR})
    {
        if ((supported & bit) != 0)
        {
            return bit;
        }
    }
    // The lowest set bit.
    return static_cast<VkCompositeAlphaFlagBitsKHR>(supported & (~supported + 1u));
}

} // namespace

std::optional<SwapchainPlan> SwapchainPlan::Build(const SurfaceSupport& support,
                                                  const SwapchainRequest& request) noexcept
{
    if (request.framebufferSize.IsEmpty())
    {
        return std::nullopt;
    }

    const VkSurfaceCapabilitiesKHR& capabilities = support.capabilities;
    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == kUndefinedExtent)
    {
        // Not std::clamp: a minimized surface may report a maximum below the minimum.
        extent.width = std::min(std::max(request.framebufferSize.width, capabilities.minImageExtent.width),
                                capabilities.maxImageExtent.width);
        extent.height =
            std::min(std::max(request.framebufferSize.height, capabilities.minImageExtent.height),
                     capabilities.maxImageExtent.height);
    }
    if (extent.width == 0 || extent.height == 0)
    {
        return std::nullopt;
    }

    const std::uint32_t maxImages = capabilities.maxImageCount != 0
                                        ? capabilities.maxImageCount
                                        : std::numeric_limits<std::uint32_t>::max();

    SwapchainPlan plan;
    plan.extent = extent;
    plan.imageCount = std::min(std::max(request.imageCount, capabilities.minImageCount), maxImages);
    plan.presentMode = SelectPresentMode(support, request.vsync);
    plan.compositeAlpha = SelectCompositeAlpha(capabilities.supportedCompositeAlpha);
    plan.preTransform = capabilities.currentTransform;
    return plan;
}

} // namespace reality::rhi
