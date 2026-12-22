#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <vector>

namespace reality::rhi
{

// Runs the count-then-fill protocol of the vkEnumerate* functions, again while the list grows.
// query is called as query(std::uint32_t* count, T* values). Empty on error.
template <typename T, typename Query>
std::vector<T> VulkanEnumerate(Query&& query)
{
    std::vector<T> values;
    VkResult result = VK_SUCCESS;
    do
    {
        std::uint32_t count = 0;
        if (query(&count, static_cast<T*>(nullptr)) != VK_SUCCESS)
        {
            return {};
        }
        values.resize(count);
        result = query(&count, values.data());
        values.resize(count);
    } while (result == VK_INCOMPLETE);

    if (result != VK_SUCCESS)
    {
        return {};
    }
    return values;
}

} // namespace reality::rhi
