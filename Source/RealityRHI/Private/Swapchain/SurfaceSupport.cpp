#include "Swapchain/SurfaceSupport.h"

#include <vulkan/vulkan.hpp>

#include <cstdint>

namespace reality::rhi
{

namespace
{

// The count-then-fill protocol, again while the list grows. Unlike VulkanEnumerate it keeps the
// result, which tells a lost surface apart.
template <typename T, typename Query>
VkResult Enumerate(std::vector<T>& values, Query&& query)
{
    VkResult result = VK_SUCCESS;
    do
    {
        std::uint32_t count = 0;
        result = query(&count, static_cast<T*>(nullptr));
        if (result != VK_SUCCESS)
        {
            return result;
        }
        values.resize(count);
        result = query(&count, values.data());
        values.resize(count);
    } while (result == VK_INCOMPLETE);
    return result;
}

} // namespace

VkResult SurfaceSupport::Query(VkPhysicalDevice gpu, VkSurfaceKHR surface, SurfaceSupport& support)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    VkResult result = api.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &support.capabilities);
    if (result != VK_SUCCESS)
    {
        return result;
    }
    result = Enumerate(support.formats, [&](std::uint32_t* count, VkSurfaceFormatKHR* values)
                       { return api.vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, count, values); });
    if (result != VK_SUCCESS)
    {
        return result;
    }
    return Enumerate(support.presentModes, [&](std::uint32_t* count, VkPresentModeKHR* values)
                     { return api.vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, count, values); });
}

} // namespace reality::rhi
