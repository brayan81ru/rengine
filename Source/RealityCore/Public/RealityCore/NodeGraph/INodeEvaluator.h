#pragma once

namespace reality::core
{

class NodeEvaluationContext;

// Computes the outputs of a node type in a GraphProgram.
//
// Immutable and shared by every node of the type, in every graph and thread: what belongs to one node, such as the
// phase of an oscillator, goes in the user data of the evaluation, by node id.
class INodeEvaluator
{
public:
    virtual ~INodeEvaluator() = default;

    // Must set every output. Returns false to stop the evaluation. The result must depend only on the context.
    [[nodiscard]] virtual bool Evaluate(NodeEvaluationContext& context) const = 0;
};

} // namespace reality::core
