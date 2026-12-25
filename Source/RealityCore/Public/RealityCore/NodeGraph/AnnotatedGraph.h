#pragma once

#include <RealityCore/NodeGraph/GraphAnnotations.h>
#include <RealityCore/NodeGraph/NodeGraph.h>

namespace reality::core
{

// A graph as a person edits it: what the canvas of the editor changes, and what the file of a graph asset has.
//
// A value type: a copy is what undo needs. Lifetime and threads: those of NodeGraph.
struct AnnotatedGraph
{
    explicit AnnotatedGraph(const NodeGraphSchema& schema) noexcept
        : m_graph(schema)
    {
    }

    NodeGraph m_graph;
    GraphAnnotations m_annotations{};
};

} // namespace reality::core
