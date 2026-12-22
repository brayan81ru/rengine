#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A graphics pipeline of a PipelineLibrary. Valid as long as the library.
enum class GraphicsPipelineId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(GraphicsPipelineId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
