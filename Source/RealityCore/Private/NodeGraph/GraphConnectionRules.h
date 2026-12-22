#pragma once

#include <RealityCore/NodeGraph/GraphEditResult.h>

namespace reality::core
{

class NodeGraphSchema;
struct GraphConnection;
struct GraphNode;

// The rules of a connection that depend only on its two nodes, shared by NodeGraph::CanConnect and by
// NodeGraphSerializer::Load, which check capacity and cycles each in its own way.
class GraphConnectionRules
{
public:
    GraphConnectionRules() = delete;

    // UnknownPin if an index is out of range. from and to are the nodes named by the connection.
    static GraphEditResult CheckPinsExist(const GraphNode& from, const GraphNode& to,
                                          const GraphConnection& connection) noexcept;

    // The pins must exist.
    static bool AreCompatible(const NodeGraphSchema& schema, const GraphNode& from, const GraphNode& to,
                              const GraphConnection& connection) noexcept;
};

} // namespace reality::core
