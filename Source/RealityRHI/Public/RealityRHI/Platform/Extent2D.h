#pragma once

#include <cstdint>

namespace reality::rhi
{

// The unit, pixels or screen coordinates, is stated by whoever uses it.
struct Extent2D
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    constexpr bool IsEmpty() const noexcept { return width == 0 || height == 0; }

    friend constexpr bool operator==(const Extent2D&, const Extent2D&) noexcept = default;
};

} // namespace reality::rhi
