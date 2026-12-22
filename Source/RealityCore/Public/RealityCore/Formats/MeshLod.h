#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A discrete level of detail. See MeshSection::Lods.
struct MeshLod
{
    std::uint32_t m_vertexCount = 0; // Not zero.
    std::uint32_t m_indexCount = 0; // Not zero, multiple of 3.
    // Range in the Submeshes section. The ranges of the LODs follow one another and cover it all.
    std::uint32_t m_firstSubmesh = 0;
    std::uint32_t m_submeshCount = 0; // Not zero.
    // Largest distance to the surface of LOD 0, in meters and mesh space, to choose the LOD by its
    // error projected on the screen. Finite; zero in LOD 0, and never smaller than in the previous LOD.
    float m_error = 0.0f;
};

static_assert(sizeof(MeshLod) == 20);
static_assert(alignof(MeshLod) == 4);
static_assert(offsetof(MeshLod, m_firstSubmesh) == 8);
static_assert(offsetof(MeshLod, m_error) == 16);
static_assert(std::is_trivially_copyable_v<MeshLod> && std::is_standard_layout_v<MeshLod>);

} // namespace reality::core
