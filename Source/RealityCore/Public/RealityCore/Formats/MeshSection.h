#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a .rmesh. Never reuse nor renumber a value: append.
//
// "Per LOD" sections have the LOD as m_index. Each LOD has its own vertices and indices, so that it
// can be loaded and released on its own. The rest have m_index zero.
// Everything has kFlagRequired except TexCoords1 and Colors.
enum class MeshSection : std::uint32_t
{
    Info = 1, // One MeshInfo.
    MaterialSlots = 2, // MeshMaterialSlot[], at least one.
    Lods = 3, // MeshLod[], from the most to the least detailed. 1 to MeshFormat::kMaxLodCount.
    Submeshes = 4, // MeshSubmesh[] of all the LODs, in their order.
    Strings = 5, // UTF-8 bytes. Optional. See FileString.

    // Per LOD. Vertex streams, all with MeshLod::m_vertexCount elements.
    Positions = 16, // MeshVertexPosition[]
    Attributes = 17, // MeshVertexAttributes[]
    TexCoords1 = 18, // MeshVertexTexCoord[]. Optional: second set, for lightmaps and details.
    Colors = 19, // MeshVertexColor[]. Optional.

    // Per LOD. Triangle list. std::uint16_t[] if the LOD has at most 65535 vertices, else
    // std::uint32_t[]. The stride of the section must agree.
    Indices = 32,
};

} // namespace reality::core
