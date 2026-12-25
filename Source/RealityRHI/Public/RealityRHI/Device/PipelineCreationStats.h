#pragma once

#include <cstdint>

namespace reality::rhi
{

// What the driver was asked to create since the Device exists. See PipelineCreationMonitor.
struct PipelineCreationStats
{
    std::uint32_t created = 0; // Pipelines of every kind, also those that failed.

    // Of those, the ones that the driver found in the VkPipelineCache of the application, and the ones for which it did
    // not say: feedback is optional in Vulkan. The rest, created - cacheHits - unknown, were compiled.
    std::uint32_t cacheHits = 0;
    std::uint32_t unknown = 0;

    // Created while a PipelineCreationBan was alive in the calling thread. Each one is a possible hitch: it must be zero.
    std::uint32_t banned = 0;

    double milliseconds = 0.0; // Added up over all the threads.
};

} // namespace reality::rhi
