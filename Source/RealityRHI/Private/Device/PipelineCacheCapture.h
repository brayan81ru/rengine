#pragma once

#include <vulkan/vulkan.h>

namespace reality::rhi
{

// Gets the handle of the VkPipelineCache that NVRHI creates and does not expose. While it lives, the function
// vkCreatePipelineCache of the shared table is replaced by one that remembers what it creates.
//
// Lifetime: only around nvrhi::vulkan::createDevice.
// Threads: one instance at a time, which the single Device of the process guarantees.
class PipelineCacheCapture
{
public:
    PipelineCacheCapture() noexcept;
    ~PipelineCacheCapture();

    PipelineCacheCapture(const PipelineCacheCapture&) = delete;
    PipelineCacheCapture& operator=(const PipelineCacheCapture&) = delete;

    // VK_NULL_HANDLE if none was created. Its owner is whoever created it.
    VkPipelineCache Get() const noexcept { return s_captured; }

private:
    static VKAPI_ATTR VkResult VKAPI_CALL Create(VkDevice device, const VkPipelineCacheCreateInfo* info,
                                                 const VkAllocationCallbacks* allocator, VkPipelineCache* cache);

    static inline PFN_vkCreatePipelineCache s_original = nullptr;
    static inline VkPipelineCache s_captured = VK_NULL_HANDLE;
};

} // namespace reality::rhi
