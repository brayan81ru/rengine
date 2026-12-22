#pragma once

#include <RealityCore/NodeGraph/ConnectionData.h>
#include <RealityCore/NodeGraph/NodeData.h>

#include <cstdint>
#include <vector>

namespace reality::core
{

// Reflected form of a NodeGraph, for ArchiveSerializer. Each file format wraps it in a type of its own with what the
// graph does not know: .rmatgraph adds the shader base that the material fills in.
struct NodeGraphData
{
    std::vector<NodeData> m_nodes; // By strictly increasing id.
    std::vector<ConnectionData> m_connections; // In the order of NodeGraph::GetConnections when written; any is read.
    std::uint32_t m_nextNodeId = 1; // Greater than every id, or zero once they run out.
};

} // namespace reality::core
