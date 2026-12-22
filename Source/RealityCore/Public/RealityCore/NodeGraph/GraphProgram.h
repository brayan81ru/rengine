#pragma once

#include <RealityCore/NodeGraph/GraphCompileError.h>
#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/INodeEvaluator.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityCore/NodeGraph/NodeImplementationRegistry.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace reality::core
{

class GraphProgramState;
class NodeGraph;

// Execution backend: the value nodes of a graph as a flat list of steps with their inputs resolved, so that an
// evaluation neither searches nor sorts. It does not run flow nodes: a state machine walks its own states and may use
// a program for the conditions.
//
// Ownership: copies what it needs of the graph, which may change or be destroyed. Refers to the schema and to the
// evaluators, which must outlive it.
// Threads: immutable. Several threads may evaluate the same program, each with its own state.
class GraphProgram
{
public:
    // Compiles the roots and what they need, in the order of GraphTopology::SortUpstream. Empty result, with the
    // reason in error, if it cannot be run. A pin whose type has GraphValueType::None cannot: MissingInput.
    [[nodiscard]] static std::optional<GraphProgram>
    Compile(const NodeGraph& graph, std::span<const NodeId> roots,
            const NodeImplementationRegistry<INodeEvaluator>& evaluators, GraphCompileError& error);

    ~GraphProgram();
    GraphProgram(GraphProgram&&) noexcept;
    GraphProgram& operator=(GraphProgram&&) noexcept;
    GraphProgram(const GraphProgram&) = delete;
    GraphProgram& operator=(const GraphProgram&) = delete;

    // Runs every step once. false if a node failed, see GraphProgramState::GetFailedNode; the values are then not
    // usable. With a reused state it does not allocate, except for strings and objects.
    // userData reaches the evaluators as it is; it is neither owned nor read here.
    [[nodiscard]] bool Evaluate(GraphProgramState& state, void* userData = nullptr) const;

    // Output of the last successful evaluation of this program with that state. nullptr if the node was not needed,
    // or does not exist. Valid until the next evaluation.
    const GraphValue* FindOutput(const GraphProgramState& state, NodeId node, std::uint32_t output) const noexcept;

private:
    friend class NodeEvaluationContext;

    struct Impl;
    explicit GraphProgram(std::unique_ptr<const Impl> impl) noexcept;

    std::unique_ptr<const Impl> m_impl;
};

} // namespace reality::core
