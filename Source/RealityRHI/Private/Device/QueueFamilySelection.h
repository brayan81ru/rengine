#pragma once

#include <cstdint>
#include <optional>
#include <span>

namespace reality::rhi
{

struct QueueFamily;

// Family of each NVRHI queue. One queue per family is created, always the first one, so the three
// families are different.
struct QueueFamilySelection
{
    std::uint32_t graphics = 0;
    std::optional<std::uint32_t> compute;
    std::optional<std::uint32_t> copy;

    // Pure function. The first family that meets each condition; families without queues never do.
    // - graphics: graphics and compute, and presentation if needsPresentation. Nothing is returned
    //   if there is none: a separate presentation queue is not supported.
    // - compute: compute without graphics.
    // - copy: transfer without graphics, compute or video, and an image transfer granularity of
    //   (1, 1, 1), because NVRHI copies regions of any size.
    static std::optional<QueueFamilySelection> Select(std::span<const QueueFamily> families,
                                                      bool needsPresentation) noexcept;
};

} // namespace reality::rhi
