#pragma once

#include <RealityCore/NodeGraph/GraphLoadError.h>
#include <RealityCore/NodeGraph/NodeGraphData.h>

namespace reality::core
{

class NodeGraph;
class TypeRegistry;

// Converts graphs to and from NodeGraphData, which ArchiveSerializer reads and writes.
//
// Stateless: safe from any thread as long as nobody modifies the objects involved.
class NodeGraphSerializer
{
public:
    NodeGraphSerializer() = delete;

    // Registers NodeGraphData and what it contains. Call it once for each registry, before Freeze.
    static void RegisterTypes(TypeRegistry& registry);

    // The same graph always gives the same data, whatever the order in which it was built with the same ids.
    // Values that are not finite are written as they are, and Load rejects them.
    [[nodiscard]] static NodeGraphData Save(const NodeGraph& graph);

    // Replaces the content of graph, which keeps its schema. Upgrades old nodes first. The data is untrusted.
    // Anything unknown is an error, because dropping it in silence would lose the work of the user: after a failure
    // the graph is as it was. Missing properties and input values take their default.
    // The time must not be quadratic: check the cycles once, at the end, and not in each connection.
    [[nodiscard]] static GraphLoadError Load(NodeGraphData data, NodeGraph& graph);
};

} // namespace reality::core
