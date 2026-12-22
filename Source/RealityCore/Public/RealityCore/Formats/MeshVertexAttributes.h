#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Vertex stream with what shading needs besides the position. See MeshSection::Attributes.
//
// Unit vectors use the octahedral mapping: v / (|x| + |y| + |z|), with the lower half (z < 0) folded
// over the diagonals, gives two values e in [-1, 1].
// Source: Cigolle et al., "A Survey of Efficient Representations for Independent Unit Vectors",
// JCGT 3(2), 2014. https://jcgt.org/published/0003/02/01/
//
// The tangent frame is that of glTF: bitangent = cross(normal, tangent) * handedness, computed per
// pixel from the interpolated vectors, as MikkTSpace expects.
struct MeshVertexAttributes
{
    // GPU format R16G16_SNORM: e = max(value / 32767, -1). -32768 is never written.
    std::int16_t m_normal[2] = {};
    // [0] as in the normal. [1] also holds the handedness, +1 or -1, in its sign, and is never zero:
    //   value = handedness * (1 + round((e.y * 0.5 + 0.5) * 32766))
    //   e.y = (abs(value) - 1) / 32766 * 2 - 1
    std::int16_t m_tangent[2] = {0, 1};
    float m_texCoord[2] = {}; // First set. Finite. Zero if the source has none.
};

static_assert(sizeof(MeshVertexAttributes) == 16);
static_assert(alignof(MeshVertexAttributes) == 4);
static_assert(offsetof(MeshVertexAttributes, m_tangent) == 4);
static_assert(offsetof(MeshVertexAttributes, m_texCoord) == 8);
static_assert(std::is_trivially_copyable_v<MeshVertexAttributes> && std::is_standard_layout_v<MeshVertexAttributes>);

} // namespace reality::core
