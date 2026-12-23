#pragma once

#include "Device/QueueFamily.h"
#include "Device/VulkanFeatures.h"

#include <RealityRHI/Device/GpuInfo.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reality::rhi
{

// Everything the engine wants to know about a GPU before creating a device. The decisions are taken
// from this data alone, so tests fill it by hand and need no GPU.
struct GpuProfile
{
    // Queries the GPU. Vulkan 1.3 structures are only queried if the GPU has that version; otherwise
    // the features stay off and DeviceConfig::Build rejects it.
    // needsPresentation: also ask GLFW which families can present. Main thread.
    static GpuProfile Read(VkInstance instance, VkPhysicalDevice gpu, bool needsPresentation);

    bool HasExtension(std::string_view name) const noexcept;

    GpuInfo info;
    std::vector<std::string> extensions;
    std::vector<QueueFamily> queueFamilies;
    VulkanFeatures features; // Supported, not enabled.

    // Of VK_KHR_portability_subset. 1 without the extension.
    std::uint32_t minVertexStrideAlignment = 1;

    // Same meaning as in DeviceCaps.
    std::uint32_t maxTextureSize2D = 0;
    float maxSamplerAnisotropy = 1.0f;
    std::uint64_t maxMemoryAllocationSize = 0;
    std::uint32_t maxBindlessTextures = 0;
    std::uint32_t maxBindlessBuffers = 0;
};

} // namespace reality::rhi
