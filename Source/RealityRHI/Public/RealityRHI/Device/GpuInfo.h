#pragma once

#include <RealityRHI/Device/GpuType.h>

#include <cstdint>
#include <string>

namespace reality::rhi
{

// Identity of a GPU and its driver.
struct GpuInfo
{
    std::string name;       // UTF-8, as reported by the driver.
    std::string driverName; // Such as "AMD proprietary driver", "radv" or "MoltenVK".
    std::string driverInfo; // Version text of the driver, in the format of each vendor.

    std::uint32_t vendorId = 0; // PCI identifiers, or the ones Khronos assigns to other vendors.
    std::uint32_t deviceId = 0;

    // Highest Vulkan version of the GPU, not the one in use, which is always 1.3.
    std::uint32_t vulkanMajor = 0;
    std::uint32_t vulkanMinor = 0;

    GpuType type = GpuType::Other;

    // Size in bytes of the largest device local heap. On integrated GPUs it is system memory.
    std::uint64_t deviceLocalMemory = 0;
};

} // namespace reality::rhi
