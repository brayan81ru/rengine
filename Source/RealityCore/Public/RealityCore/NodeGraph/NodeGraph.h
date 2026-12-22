#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/GraphEditResult.h>
#include <RealityCore/NodeGraph/GraphNode.h>
#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <span>
#include <vector>

namespace reality::core
{

class NodeGraphSchema;
struct NodeType;

// Nodes and typed connections. It only describes: GraphProgram runs it, GraphCodeSession generates code from it, and
// state machines walk it on their own.
//
// It is valid at every moment: the connections join existing pins of compatible types, within their capacity, and
// those of PinKind::Value form no cycle. The algorithms rely on it and do not check it again.
//
// Ownership: owns its nodes. A value type: a copy is independent, for instance for undo.
// Lifetime: the schema must be frozen and outlive the graph. Pointers and spans are valid until the next change.
// Threads: not synchronized; const functions are safe from any thread while nobody changes it.
class NodeGraph
{
public:
    explicit NodeGraph(const NodeGraphSchema& schema) noexcept
        : m_schema(&schema)
    {
    }

    const NodeGraphSchema& GetSchema() const noexcept { return *m_schema; }

    // type must belong to the schema. The node starts with the default values. It gets the next id; no node, if a
    // file left the graph without ids.
    NodeId AddNode(const NodeType& type, const glm::vec2& position = glm::vec2(0.0f));

    // Together with its connections.
    GraphEditResult RemoveNode(NodeId node);

    // The value must have the type of the default one.
    GraphEditResult SetProperty(NodeId node, std::uint32_t property, GraphValue value);
    GraphEditResult SetInputValue(NodeId node, std::uint32_t input, GraphValue value);
    GraphEditResult SetPosition(NodeId node, const glm::vec2& position);

    // What Connect would return, for an editor to highlight the valid pins.
    GraphEditResult CanConnect(const GraphConnection& connection) const;
    GraphEditResult Connect(const GraphConnection& connection);
    GraphEditResult Disconnect(const GraphConnection& connection);

    const GraphNode* FindNode(NodeId node) const noexcept; // nullptr if there is none.

    std::span<const GraphNode> GetNodes() const noexcept { return m_nodes; } // By increasing id.
    std::span<const GraphConnection> GetConnections() const noexcept { return m_connections; } // Sorted.

    // Connections that arrive to an input, sorted: by source node, then by output. Empty if it does not exist.
    std::span<const GraphConnection> GetIncoming(NodeId node, std::uint32_t input) const noexcept;

    // Connections that leave an output, sorted. Linear in the number of connections of the graph.
    std::vector<GraphConnection> GetOutgoing(NodeId node, std::uint32_t output) const;

private:
    friend class NodeGraphSerializer; // Restores the ids.

    const NodeGraphSchema* m_schema;
    std::vector<GraphNode> m_nodes;
    std::vector<GraphConnection> m_connections;
    std::uint32_t m_nextNodeId = 1; // Zero once the ids run out.
};

} // namespace reality::core
