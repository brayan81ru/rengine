#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// The triangles of a LOD with the same material: one draw. See MeshSection::Submeshes.
struct MeshSubmesh
{
    // Range in the Indices section of its LOD. The ranges of the submeshes of a LOD follow one another
    // and cover it all. Index values count from the first vertex of the LOD.
    std::uint32_t m_firstIndex = 0;
    std::uint32_t m_indexCount = 0; // Not zero, multiple of 3.
    std::uint32_t m_materialSlot = 0; // Index in the MaterialSlots section.
    // Box around its vertices, in mesh space and meters. Finite, min <= max.
    float m_boundsMin[3] = {};
    float m_boundsMax[3] = {};
};

static_assert(sizeof(MeshSubmesh) == 36);
static_assert(alignof(MeshSubmesh) == 4);
static_assert(offsetof(MeshSubmesh, m_materialSlot) == 8);
static_assert(offsetof(MeshSubmesh, m_boundsMin) == 12);
static_assert(offsetof(MeshSubmesh, m_boundsMax) == 24);
static_assert(std::is_trivially_copyable_v<MeshSubmesh> && std::is_standard_layout_v<MeshSubmesh>);

} // namespace reality::core
