#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A texture of a RenderGraph. Valid until its next Reset. Its value is the index in
// RenderGraph::GetResources, shared with RdgBufferId.
enum class RdgTextureId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(RdgTextureId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
