#pragma once

#include <RealityRHI/Device/PipelineCreationStats.h>

namespace reality::rhi
{

// Counts every pipeline that Vulkan creates, whoever asks for it, so that a test can tell whether a frame created one and
// whether a second run compiled any. Always on, also in Shipping: it costs nothing next to creating a pipeline.
//
// Device::Create installs it as PipelineCacheCapture does: it replaces vkCreateGraphicsPipelines,
// vkCreateComputePipelines and, if loaded, vkCreateRayTracingPipelinesKHR in the shared table of Vulkan-Hpp, which NVRHI
// uses. Each call gets a VkPipelineCreationFeedbackCreateInfo (Vulkan 1.3) in front of its pNext, with one element for
// each stage. Feedback without VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT counts as unknown.
//
// Ownership: none. There is a single Device in the process; the counters start at zero with it.
// Threads: any.
class PipelineCreationMonitor
{
public:
    PipelineCreationMonitor() = delete;

    // Not a snapshot of one instant: other threads may be creating pipelines.
    static PipelineCreationStats GetStats() noexcept;
};

} // namespace reality::rhi
