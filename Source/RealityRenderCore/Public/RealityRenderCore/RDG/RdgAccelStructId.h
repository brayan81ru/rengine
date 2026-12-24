#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A top level acceleration structure of a RenderGraph. Valid until its next Reset. Its value is the index in
// RenderGraph::GetResources, shared with RdgTextureId and RdgBufferId.
enum class RdgAccelStructId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(RdgAccelStructId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
