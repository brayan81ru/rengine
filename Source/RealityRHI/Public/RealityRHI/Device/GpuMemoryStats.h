#pragma once

#include <cstdint>

namespace reality::rhi
{

// Memory of the GPU that this process uses, in bytes: the sum of the heaps that are local to the device. By Device::QueryMemory.
//
// Source: VK_EXT_memory_budget, VkPhysicalDeviceMemoryBudgetPropertiesEXT, through vkGetPhysicalDeviceMemoryProperties2. The
// values are estimates of the driver, of everything in the process, and change with what other programs do.
struct GpuMemoryStats
{
    std::uint64_t used = 0; // heapUsage.
    std::uint64_t budget = 0; // heapBudget: beyond it, allocations may fail or be moved to the memory of the CPU.
};

} // namespace reality::rhi
