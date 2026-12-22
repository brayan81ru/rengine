#pragma once

#include <type_traits>

namespace reality::core
{

// Vertex stream with an additional set of texture coordinates. Finite.
// See MeshSection::TexCoords1. GPU format: R32G32_FLOAT.
struct MeshVertexTexCoord
{
    float m_texCoord[2] = {};
};

static_assert(sizeof(MeshVertexTexCoord) == 8);
static_assert(alignof(MeshVertexTexCoord) == 4);
static_assert(std::is_trivially_copyable_v<MeshVertexTexCoord> && std::is_standard_layout_v<MeshVertexTexCoord>);

} // namespace reality::core
