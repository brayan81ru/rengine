#include "Device/PipelineCacheCapture.h"

#include <vulkan/vulkan.hpp>

namespace reality::rhi
{

PipelineCacheCapture::PipelineCacheCapture() noexcept
{
    s_original = VULKAN_HPP_DEFAULT_DISPATCHER.vkCreatePipelineCache;
    s_captured = VK_NULL_HANDLE;
    VULKAN_HPP_DEFAULT_DISPATCHER.vkCreatePipelineCache = &Create;
}

PipelineCacheCapture::~PipelineCacheCapture()
{
    VULKAN_HPP_DEFAULT_DISPATCHER.vkCreatePipelineCache = s_original;
    s_captured = VK_NULL_HANDLE;
}

VkResult PipelineCacheCapture::Create(VkDevice device, const VkPipelineCacheCreateInfo* info,
                                      const VkAllocationCallbacks* allocator, VkPipelineCache* cache)
{
    const VkResult result = s_original(device, info, allocator, cache);
    if (result == VK_SUCCESS)
    {
        s_captured = *cache;
    }
    return result;
}

} // namespace reality::rhi
