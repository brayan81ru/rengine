#pragma once

#include <atomic>
#include <cstdint>

namespace reality::rhi
{

// Messages reported by the Vulkan validation layers and by NVRHI. Lets a test require zero errors,
// including those of the creation and the destruction of the Device: read it after destroying it.
//
// Ownership: the caller of Device::Create, which must keep it alive longer than the Device.
// Threads: any thread may read it; messages arrive on whichever thread caused them.
struct DeviceMessageCounters
{
    std::atomic<std::uint32_t> errors{0};
    std::atomic<std::uint32_t> warnings{0};
};

} // namespace reality::rhi
