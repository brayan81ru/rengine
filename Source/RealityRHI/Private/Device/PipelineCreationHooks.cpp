#include "Device/PipelineCreationHooks.h"

#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/PipelineCreationBan.h>

#include <vulkan/vulkan.hpp>

#include <chrono>
#include <cstddef>
#include <vector>

namespace reality::rhi
{

namespace
{

// The one that somebody else already put in the chain, or nullptr. Vulkan allows only one.
const VkPipelineCreationFeedbackCreateInfo* FindFeedback(const void* chain) noexcept
{
    for (auto* next = static_cast<const VkBaseInStructure*>(chain); next != nullptr; next = next->pNext)
    {
        if (next->sType == VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO)
        {
            return reinterpret_cast<const VkPipelineCreationFeedbackCreateInfo*>(next);
        }
    }
    return nullptr;
}

} // namespace

template <typename Info, typename StageCount, typename Create>
VkResult PipelineCreationHooks::Count(const Info* infos, std::uint32_t count, StageCount&& stageCount, Create&& create)
{
    std::vector<Info> copies(infos, infos + count);
    std::vector<VkPipelineCreationFeedbackCreateInfo> requests(count);
    std::vector<VkPipelineCreationFeedback> results(count);
    std::vector<std::vector<VkPipelineCreationFeedback>> stages(count);
    std::vector<const VkPipelineCreationFeedback*> feedback(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        if (const VkPipelineCreationFeedbackCreateInfo* const existing = FindFeedback(copies[i].pNext))
        {
            feedback[i] = existing->pPipelineCreationFeedback;
            continue;
        }
        stages[i].resize(stageCount(copies[i]));
        requests[i].sType = VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO;
        requests[i].pNext = copies[i].pNext;
        requests[i].pPipelineCreationFeedback = &results[i];
        requests[i].pipelineStageCreationFeedbackCount = static_cast<std::uint32_t>(stages[i].size());
        requests[i].pPipelineStageCreationFeedbacks = stages[i].data();
        copies[i].pNext = &requests[i];
        feedback[i] = &results[i];
    }

    const auto start = std::chrono::steady_clock::now();
    const VkResult result = create(copies.data());
    s_nanoseconds += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count());

    for (std::size_t i = 0; i < count; ++i)
    {
        ++s_created;
        const VkPipelineCreationFeedbackFlags flags = feedback[i]->flags;
        if ((flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT) == 0)
        {
            ++s_unknown;
        }
        else if ((flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT) != 0)
        {
            ++s_cacheHits;
        }
        if (PipelineCreationBan::IsActive() && s_banned++ == 0)
        {
            REALITY_LOG(LogRHI, Error, "A pipeline was created inside a frame: it may be seen as a hitch");
        }
    }
    return result;
}

void PipelineCreationHooks::Install() noexcept
{
    auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    s_created = 0;
    s_cacheHits = 0;
    s_unknown = 0;
    s_banned = 0;
    s_nanoseconds = 0;
    s_graphics = api.vkCreateGraphicsPipelines;
    s_compute = api.vkCreateComputePipelines;
    s_rayTracing = api.vkCreateRayTracingPipelinesKHR;
    api.vkCreateGraphicsPipelines = &CreateGraphics;
    api.vkCreateComputePipelines = &CreateCompute;
    if (s_rayTracing != nullptr)
    {
        api.vkCreateRayTracingPipelinesKHR = &CreateRayTracing;
    }
}

PipelineCreationStats PipelineCreationHooks::GetStats() noexcept
{
    PipelineCreationStats stats;
    stats.created = s_created;
    stats.cacheHits = s_cacheHits;
    stats.unknown = s_unknown;
    stats.banned = s_banned;
    stats.milliseconds = static_cast<double>(s_nanoseconds.load()) / 1.0e6;
    return stats;
}

VKAPI_ATTR VkResult VKAPI_CALL PipelineCreationHooks::CreateGraphics(VkDevice device, VkPipelineCache cache,
                                                                     std::uint32_t count,
                                                                     const VkGraphicsPipelineCreateInfo* infos,
                                                                     const VkAllocationCallbacks* allocator,
                                                                     VkPipeline* pipelines)
{
    return Count(
        infos, count, [](const VkGraphicsPipelineCreateInfo& info) { return info.stageCount; },
        [&](const VkGraphicsPipelineCreateInfo* copies)
        { return s_graphics(device, cache, count, copies, allocator, pipelines); });
}

VKAPI_ATTR VkResult VKAPI_CALL PipelineCreationHooks::CreateCompute(VkDevice device, VkPipelineCache cache,
                                                                    std::uint32_t count,
                                                                    const VkComputePipelineCreateInfo* infos,
                                                                    const VkAllocationCallbacks* allocator,
                                                                    VkPipeline* pipelines)
{
    return Count(
        infos, count, [](const VkComputePipelineCreateInfo&) { return 1u; },
        [&](const VkComputePipelineCreateInfo* copies)
        { return s_compute(device, cache, count, copies, allocator, pipelines); });
}

VKAPI_ATTR VkResult VKAPI_CALL PipelineCreationHooks::CreateRayTracing(
    VkDevice device, VkDeferredOperationKHR operation, VkPipelineCache cache, std::uint32_t count,
    const VkRayTracingPipelineCreateInfoKHR* infos, const VkAllocationCallbacks* allocator, VkPipeline* pipelines)
{
    return Count(
        infos, count, [](const VkRayTracingPipelineCreateInfoKHR& info) { return info.stageCount; },
        [&](const VkRayTracingPipelineCreateInfoKHR* copies)
        { return s_rayTracing(device, operation, cache, count, copies, allocator, pipelines); });
}

} // namespace reality::rhi
