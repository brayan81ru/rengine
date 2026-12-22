#pragma once

#include <type_traits>

namespace reality::core
{

// Vertex stream with only the position, in mesh space and meters. Finite.
// On its own because depth passes, shadows and BLAS read nothing else. See MeshSection::Positions.
// GPU format: R32G32B32_FLOAT.
struct MeshVertexPosition
{
    float m_position[3] = {};
};

// The stride of every vertex stream is a multiple of 4, which MoltenVK requires.
static_assert(sizeof(MeshVertexPosition) == 12);
static_assert(alignof(MeshVertexPosition) == 4);
static_assert(std::is_trivially_copyable_v<MeshVertexPosition> && std::is_standard_layout_v<MeshVertexPosition>);

} // namespace reality::core
