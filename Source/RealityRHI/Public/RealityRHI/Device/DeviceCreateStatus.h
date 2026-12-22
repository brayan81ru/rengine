#pragma once

#include <cstdint>

namespace reality::rhi
{

// Outcome of Device::Create. Separates what the user can fix from an error of the engine, and tells
// tests when the machine simply has no GPU.
enum class DeviceCreateStatus : std::uint8_t
{
    Success,
    // No Vulkan loader, no driver installed, or older than Vulkan 1.3.
    VulkanUnavailable,
    // There are GPUs, but none has what the engine requires. The log says what each one lacks.
    NoCompatibleGpu,
    // Any other error: another Device exists, out of memory, or a call that should have worked.
    Failed,
};

} // namespace reality::rhi
