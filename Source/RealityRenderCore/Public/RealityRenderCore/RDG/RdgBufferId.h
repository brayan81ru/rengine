#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A buffer of a RenderGraph. Valid until its next Reset. Its value is the index in
// RenderGraph::GetResources, shared with RdgTextureId.
enum class RdgBufferId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(RdgBufferId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
