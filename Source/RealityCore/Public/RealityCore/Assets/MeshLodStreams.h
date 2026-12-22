#pragma once

#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityCore/Formats/MeshVertexTexCoord.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::core
{

// The vertices and indices of a LOD of a mesh, ready to be copied to the GPU. Does not own them: they are in
// the file of the MeshView. Every stream that is not empty has MeshLod::m_vertexCount elements.
struct MeshLodStreams
{
    std::span<const MeshVertexPosition> m_positions;
    std::span<const MeshVertexAttributes> m_attributes;
    std::span<const MeshVertexTexCoord> m_texCoords1; // Empty if the mesh does not have it.
    std::span<const MeshVertexColor> m_colors; // Empty if the mesh does not have it.

    // MeshLod::m_indexCount indices of m_indexStride bytes, all of them smaller than the number of vertices.
    // With a stride of 2, the size may not be a multiple of 4.
    std::span<const std::byte> m_indices;
    std::uint32_t m_indexStride = 0; // 2 or 4.
};

} // namespace reality::core
