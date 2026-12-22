#pragma once

#include <vulkan/vulkan.h>

#include <vector>

namespace reality::rhi
{

// What a surface allows on a GPU. Plain data, so that tests can invent surfaces.
struct SurfaceSupport
{
    // Overwrites support. Anything other than VK_SUCCESS leaves it unspecified; it may be
    // VK_ERROR_SURFACE_LOST_KHR.
    //
    // capabilities changes with the window: query again before each creation of a swapchain.
    static VkResult Query(VkPhysicalDevice gpu, VkSurfaceKHR surface, SurfaceSupport& support);

    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

} // namespace reality::rhi
