#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <type_traits>

namespace reality::editorui
{

// Multiplies every member of a struct that only has float members, such as EditorMetrics. A member added to the struct is
// scaled without having to list it anywhere. The constraints catch most other members, but not a 32-bit integer.
template <typename Metrics>
    requires(std::is_trivially_copyable_v<Metrics> && alignof(Metrics) == alignof(float)
             && sizeof(Metrics) % sizeof(float) == 0)
[[nodiscard]] constexpr Metrics ScaleMetrics(const Metrics& metrics, float scale) noexcept
{
    auto values = std::bit_cast<std::array<float, sizeof(Metrics) / sizeof(float)>>(metrics);
    for (float& value : values)
    {
        value *= scale;
    }
    return std::bit_cast<Metrics>(values);
}

} // namespace reality::editorui
