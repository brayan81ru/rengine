#include "Device/QueueFamilySelection.h"

#include "Device/QueueFamily.h"

namespace reality::rhi
{

std::optional<QueueFamilySelection> QueueFamilySelection::Select(std::span<const QueueFamily> families,
                                                                 bool needsPresentation) noexcept
{
    constexpr VkQueueFlags kNotForCopies = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT |
                                           VK_QUEUE_VIDEO_DECODE_BIT_KHR | VK_QUEUE_VIDEO_ENCODE_BIT_KHR;

    std::optional<std::uint32_t> graphicsFamily;
    QueueFamilySelection selection;
    for (std::uint32_t index = 0; index < families.size(); ++index)
    {
        const VkQueueFamilyProperties& properties = families[index].properties;
        if (properties.queueCount == 0)
        {
            continue;
        }

        const VkQueueFlags flags = properties.queueFlags;
        const bool isGraphics = (flags & VK_QUEUE_GRAPHICS_BIT) != 0;
        const bool isCompute = (flags & VK_QUEUE_COMPUTE_BIT) != 0;
        const VkExtent3D granularity = properties.minImageTransferGranularity;

        if (!graphicsFamily && isGraphics && isCompute && (!needsPresentation || families[index].canPresent))
        {
            graphicsFamily = index;
        }
        if (!selection.compute && isCompute && !isGraphics)
        {
            selection.compute = index;
        }
        if (!selection.copy && (flags & VK_QUEUE_TRANSFER_BIT) != 0 && (flags & kNotForCopies) == 0 &&
            granularity.width == 1 && granularity.height == 1 && granularity.depth == 1)
        {
            selection.copy = index;
        }
    }

    if (!graphicsFamily)
    {
        return std::nullopt;
    }
    selection.graphics = *graphicsFamily;
    return selection;
}

} // namespace reality::rhi
