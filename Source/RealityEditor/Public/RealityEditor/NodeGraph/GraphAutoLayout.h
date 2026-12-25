#pragma once

#include <RealityEditor/NodeGraph/GraphGeometry.h>

namespace reality::core
{
struct AnnotatedGraph;
}

namespace reality::editor
{

// Places the nodes in columns by how far they are from the nodes that nobody reads, such as the output of a material, which
// go to the right. Inside of a column they are ordered by the average height of what they are connected to (barycenter
// heuristic: Sugiyama, Tagawa and Toda, "Methods for Visual Understanding of Hierarchical System Structures", 1981), and
// no two nodes overlap, with their real sizes.
//
// Deterministic. Stateless. Threads: that of the graph.
class GraphAutoLayout
{
public:
    GraphAutoLayout() = delete;

    // Only changes positions. Comments stay where they are.
    static void Apply(core::AnnotatedGraph& graph, const GraphGeometry::Metrics& metrics);
};

} // namespace reality::editor
