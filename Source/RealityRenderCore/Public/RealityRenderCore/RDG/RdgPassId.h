#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A pass of a RenderGraph: its position in the order of declaration. Valid until the next Reset.
enum class RdgPassId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(RdgPassId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
