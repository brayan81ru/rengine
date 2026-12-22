#pragma once

#include <cstdint>

namespace reality::rendercore
{

// A pipeline with a mesh shader of a PipelineLibrary. Valid as long as the library.
enum class MeshletPipelineId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

constexpr std::uint32_t ToIndex(MeshletPipelineId id) noexcept
{
    return static_cast<std::uint32_t>(id);
}

} // namespace reality::rendercore
