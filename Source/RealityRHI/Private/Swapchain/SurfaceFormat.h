#pragma once

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.h>

#include <optional>
#include <span>

namespace reality::rhi
{

// Format of the back buffers, for NVRHI and for Vulkan.
struct SurfaceFormat
{
    // Pure function. SBGRA8_UNORM or else SRGBA8_UNORM, both with
    // VK_COLOR_SPACE_SRGB_NONLINEAR_KHR. Nothing if the surface has neither. The order of available
    // does not matter.
    static std::optional<SurfaceFormat> Select(std::span<const VkSurfaceFormatKHR> available) noexcept;

    nvrhi::Format format = nvrhi::Format::UNKNOWN;
    VkSurfaceFormatKHR vulkan{};
};

} // namespace reality::rhi
