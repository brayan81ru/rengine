#include "Swapchain/SurfaceFormat.h"

#include <algorithm>

namespace reality::rhi
{

std::optional<SurfaceFormat> SurfaceFormat::Select(std::span<const VkSurfaceFormatKHR> available) noexcept
{
    constexpr SurfaceFormat kPreferred[] = {
        {nvrhi::Format::SBGRA8_UNORM, {VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}},
        {nvrhi::Format::SRGBA8_UNORM, {VK_FORMAT_R8G8B8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}},
    };
    for (const SurfaceFormat& candidate : kPreferred)
    {
        const bool isAvailable = std::any_of(
            available.begin(), available.end(), [&](const VkSurfaceFormatKHR& format)
            { return format.format == candidate.vulkan.format &&
                     format.colorSpace == candidate.vulkan.colorSpace; });
        if (isAvailable)
        {
            return candidate;
        }
    }
    return std::nullopt;
}

} // namespace reality::rhi
