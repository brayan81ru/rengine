#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::cooker
{

// Some triangles of a mesh with their vertices renumbered from zero, so that what is done with a few of them does not
// cost as much as the whole mesh. It is reused: Load replaces its content.
class LocalMesh
{
public:
    // vertexCount: of the whole mesh.
    explicit LocalMesh(std::size_t vertexCount);

    // indices: of the whole mesh, a triangle list. positions: three floats for each vertex of the whole mesh.
    void Load(std::span<const std::uint32_t> indices, std::span<const float> positions);

    // Of the local vertices: their index in the whole mesh, and their positions.
    const std::vector<std::uint32_t>& GetVertices() const noexcept { return m_vertices; }
    const std::vector<float>& GetPositions() const noexcept { return m_positions; }
    // The loaded triangles, with local indices.
    const std::vector<std::uint32_t>& GetIndices() const noexcept { return m_indices; }

private:
    std::vector<std::uint32_t> m_remap; // Of the whole mesh: local index, or none.
    std::vector<std::uint32_t> m_vertices;
    std::vector<std::uint32_t> m_indices;
    std::vector<float> m_positions;
};

} // namespace reality::cooker
