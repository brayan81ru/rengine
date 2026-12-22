#pragma once

#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <vector>

namespace reality::core
{

// Values of one execution of a GraphProgram. Reuse it to avoid allocations.
//
// A value type. It may be used with several programs, one after another.
// Threads: not synchronized: one for each thread that evaluates.
class GraphProgramState
{
public:
    // The node that stopped the last evaluation. No node if it succeeded.
    NodeId GetFailedNode() const noexcept { return m_failedNode; }

private:
    friend class GraphProgram;
    friend class NodeEvaluationContext;

    std::vector<GraphValue> m_values; // Laid out by the program.
    NodeId m_failedNode;
};

} // namespace reality::core
