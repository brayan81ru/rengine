#pragma once

#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Vertex stream with a linear RGBA color, which multiplies the base color, as COLOR_0 of glTF.
// See MeshSection::Colors. GPU format: R8G8B8A8_UNORM.
struct MeshVertexColor
{
    std::uint8_t m_rgba[4] = {255, 255, 255, 255};
};

static_assert(sizeof(MeshVertexColor) == 4);
static_assert(alignof(MeshVertexColor) == 1);
static_assert(std::is_trivially_copyable_v<MeshVertexColor> && std::is_standard_layout_v<MeshVertexColor>);

} // namespace reality::core
