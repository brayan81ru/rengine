#pragma once

#include <type_traits>

namespace reality::core
{

// Data of a whole mesh. See MeshSection::Info.
struct MeshInfo
{
    // Box around the positions of every LOD, in mesh space and meters. Finite, min <= max.
    float m_boundsMin[3] = {};
    float m_boundsMax[3] = {};
};

static_assert(sizeof(MeshInfo) == 24);
static_assert(alignof(MeshInfo) == 4);
static_assert(std::is_trivially_copyable_v<MeshInfo> && std::is_standard_layout_v<MeshInfo>);

} // namespace reality::core
