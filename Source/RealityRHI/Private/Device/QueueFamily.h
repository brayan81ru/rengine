#pragma once

#include <vulkan/vulkan.h>

namespace reality::rhi
{

// A queue family of a GPU. Its index is its position in GpuProfile::queueFamilies.
struct QueueFamily
{
    VkQueueFamilyProperties properties{};
    bool canPresent = false; // Always false if the device does not present.
};

} // namespace reality::rhi
