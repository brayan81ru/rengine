#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>

namespace reality::renderer
{

// The header of a list that one compute shader fills and another one goes through: WorkQueueHeader of
// Shaders/Culling/WorkQueue.hlsli. It is alone in its buffer, which is also the argument of dispatchIndirect, because a
// pass cannot write the items of one list while it reads the arguments of another one in the same buffer.
//
// Whoever adds an item takes its place with InterlockedAdd of itemCount and, if it fits, raises groupsX with
// InterlockedMax to place / kGroupSize + 1: no pass is needed between them. If it does not fit, it is dropped and
// counted in CullingCounters. So itemCount may exceed the capacity, and whoever reads limits it.
struct WorkQueueHeader
{
    static constexpr std::uint32_t kGroupSize = 64; // Items for each group of threads of the consumers.
    // Vulkan guarantees 65535 groups for each dispatch.
    static constexpr std::uint32_t kMaxCapacity = 65535u * kGroupSize;

    std::uint32_t groupsX = 0;
    std::uint32_t groupsY = 1;
    std::uint32_t groupsZ = 1;
    std::uint32_t itemCount = 0;
};

static_assert(sizeof(WorkQueueHeader) == 16);
static_assert(offsetof(WorkQueueHeader, groupsZ) == offsetof(nvrhi::DispatchIndirectArguments, groupsZ));

} // namespace reality::renderer
