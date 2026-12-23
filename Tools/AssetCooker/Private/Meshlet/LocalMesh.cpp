#include <Meshlet/LocalMesh.h>

#include <limits>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

} // namespace

LocalMesh::LocalMesh(std::size_t vertexCount)
    : m_remap(vertexCount, kNone)
{
}

void LocalMesh::Load(std::span<const std::uint32_t> indices, std::span<const float> positions)
{
    for (const std::uint32_t vertex : m_vertices)
    {
        m_remap[vertex] = kNone;
    }
    m_vertices.clear();
    m_indices.clear();
    m_positions.clear();
    for (const std::uint32_t index : indices)
    {
        if (m_remap[index] == kNone)
        {
            m_remap[index] = static_cast<std::uint32_t>(m_vertices.size());
            m_vertices.push_back(index);
            const float* const position = positions.data() + std::size_t{index} * 3;
            m_positions.insert(m_positions.end(), position, position + 3);
        }
        m_indices.push_back(m_remap[index]);
    }
}

} // namespace reality::cooker
