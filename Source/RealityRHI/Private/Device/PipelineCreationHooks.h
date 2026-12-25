#pragma once

#include <RealityRHI/Device/PipelineCreationStats.h>

#include <vulkan/vulkan.h>

#include <atomic>
#include <cstdint>

namespace reality::rhi
{

// The replacements of vkCreate*Pipelines behind PipelineCreationMonitor, and its counters.
//
// Lifetime: Install once per device, right after its functions are loaded in the shared table of Vulkan-Hpp. Loading the
// functions of another device removes them.
// Threads: Install and the creation of the device are one thread; the rest is safe from any.
class PipelineCreationHooks
{
public:
    PipelineCreationHooks() = delete;

    static void Install() noexcept; // Also puts the counters at zero.
    static PipelineCreationStats GetStats() noexcept;

private:
    static VKAPI_ATTR VkResult VKAPI_CALL CreateGraphics(VkDevice device, VkPipelineCache cache, std::uint32_t count,
                                                         const VkGraphicsPipelineCreateInfo* infos,
                                                         const VkAllocationCallbacks* allocator, VkPipeline* pipelines);
    static VKAPI_ATTR VkResult VKAPI_CALL CreateCompute(VkDevice device, VkPipelineCache cache, std::uint32_t count,
                                                        const VkComputePipelineCreateInfo* infos,
                                                        const VkAllocationCallbacks* allocator, VkPipeline* pipelines);
    static VKAPI_ATTR VkResult VKAPI_CALL CreateRayTracing(VkDevice device, VkDeferredOperationKHR operation,
                                                           VkPipelineCache cache, std::uint32_t count,
                                                           const VkRayTracingPipelineCreateInfoKHR* infos,
                                                           const VkAllocationCallbacks* allocator,
                                                           VkPipeline* pipelines);

    // Calls create with copies of the infos that ask for the creation feedback, and counts what it says.
    template <typename Info, typename StageCount, typename Create>
    static VkResult Count(const Info* infos, std::uint32_t count, StageCount&& stageCount, Create&& create);

    static inline PFN_vkCreateGraphicsPipelines s_graphics = nullptr;
    static inline PFN_vkCreateComputePipelines s_compute = nullptr;
    static inline PFN_vkCreateRayTracingPipelinesKHR s_rayTracing = nullptr;
    static inline std::atomic<std::uint32_t> s_created{0};
    static inline std::atomic<std::uint32_t> s_cacheHits{0};
    static inline std::atomic<std::uint32_t> s_unknown{0};
    static inline std::atomic<std::uint32_t> s_banned{0};
    static inline std::atomic<std::uint64_t> s_nanoseconds{0};
};

} // namespace reality::rhi
