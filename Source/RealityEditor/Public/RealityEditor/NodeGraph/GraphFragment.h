#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphNode.h>
#include <RealityCore/NodeGraph/GraphConnection.h>

#include <any>
#include <vector>

namespace reality::core
{
class NodeGraphSchema;
}

namespace reality::editor
{

// Nodes that were copied, with the connections between them. A value type.
struct GraphFragment
{
    const core::NodeGraphSchema* m_schema = nullptr; // It can only be pasted in a graph of the same one, which outlives it.
    std::vector<core::GraphNode> m_nodes{}; // With the ids that they had, which only m_connections uses.
    std::vector<core::GraphConnection> m_connections{};
    glm::vec2 m_origin{0.0f}; // The top left corner of all of them.
    std::any m_data{}; // INodeGraphDocument::CopyData of the document where they were copied.

    bool IsEmpty() const noexcept { return m_nodes.empty(); }
};

} // namespace reality::editor
