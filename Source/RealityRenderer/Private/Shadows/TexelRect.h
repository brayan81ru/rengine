#pragma once

#include <algorithm>
#include <cstdint>

namespace reality::renderer
{

// Part of a shadow map: from its first texel to the one after the last.
struct TexelRect
{
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t right = 0;
    std::uint32_t bottom = 0;

    bool IsEmpty() const noexcept { return left >= right || top >= bottom; }

    // The smallest one with both. An empty one adds nothing.
    TexelRect GetUnion(const TexelRect& other) const noexcept
    {
        if (IsEmpty() || other.IsEmpty())
        {
            return IsEmpty() ? other : *this;
        }
        return {std::min(left, other.left), std::min(top, other.top), std::max(right, other.right),
                std::max(bottom, other.bottom)};
    }

    bool operator==(const TexelRect&) const = default;
};

} // namespace reality::renderer
