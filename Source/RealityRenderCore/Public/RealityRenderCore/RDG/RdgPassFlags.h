#pragma once

#include <cstdint>

namespace reality::rendercore
{

enum class RdgPassFlags : std::uint8_t
{
    None = 0,
    // Runs even if nothing uses what it writes: readbacks and other effects that the graph cannot see.
    NeverCull = 1 << 0,
    // Has a render pass of its own.
    NeverMerge = 1 << 1,
    // NVRHI also places its automatic barriers inside of the pass, for external code that changes the
    // state of the resources on its own, such as upscalers. Implies NeverMerge. The graph continues from
    // whatever state the resources are left in.
    AutomaticBarriers = 1 << 2
};

constexpr RdgPassFlags operator|(RdgPassFlags a, RdgPassFlags b) noexcept
{
    return static_cast<RdgPassFlags>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

constexpr bool HasFlag(RdgPassFlags flags, RdgPassFlags flag) noexcept
{
    return (static_cast<std::uint8_t>(flags) & static_cast<std::uint8_t>(flag)) != 0;
}

} // namespace reality::rendercore
