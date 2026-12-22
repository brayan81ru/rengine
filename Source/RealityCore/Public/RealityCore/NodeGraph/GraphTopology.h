#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <span>
#include <vector>

namespace reality::core
{

class NodeGraph;

// Orders of the nodes by their PinKind::Value connections: each node goes after those that feed it. Among the nodes
// that could go next, the one with the lowest id goes first, so the order depends only on the content of the graph.
//
// It cannot fail, because a NodeGraph has no value cycles. Not recursive: the graph may be a very long chain.
// Stateless. Source: A. B. Kahn, "Topological sorting of large networks", 1962.
class GraphTopology
{
public:
    GraphTopology() = delete;

    [[nodiscard]] static std::vector<NodeId> Sort(const NodeGraph& graph);

    // Only the roots and what they need, so that nodes without effect on them cost nothing. It includes the flow
    // nodes that it reaches, but does not go past them unless they are roots: they do not run on demand.
    // Unknown roots are ignored.
    [[nodiscard]] static std::vector<NodeId> SortUpstream(const NodeGraph& graph, std::span<const NodeId> roots);
};

} // namespace reality::core
