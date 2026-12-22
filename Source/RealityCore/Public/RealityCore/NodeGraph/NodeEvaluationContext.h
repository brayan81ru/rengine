#pragma once

#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <variant>

namespace reality::core
{

class GraphProgram;
class GraphProgramState;

// What an INodeEvaluator sees of its node. Pins and properties are indices in its NodeType, and must exist.
// Lifetime: only during the call. The references are valid until the call returns.
class NodeEvaluationContext
{
public:
    NodeEvaluationContext(const NodeEvaluationContext&) = delete;
    NodeEvaluationContext& operator=(const NodeEvaluationContext&) = delete;

    NodeId GetNodeId() const noexcept;

    // Values of an input: its connections, in the order of NodeGraph::GetIncoming, or its constant if it has none.
    // So it is one for a Single input.
    std::uint32_t GetInputCount(std::uint32_t input) const noexcept;
    const GraphValue& GetInput(std::uint32_t input, std::uint32_t index = 0) const noexcept;
    bool IsConnected(std::uint32_t input) const noexcept;

    const GraphValue& GetProperty(std::uint32_t property) const noexcept;

    // T must be the type of the pin, already converted from that of the output that feeds it.
    template <class T>
    const T& GetInputAs(std::uint32_t input, std::uint32_t index = 0) const
    {
        return std::get<T>(GetInput(input, index));
    }

    template <class T>
    const T& GetPropertyAs(std::uint32_t property) const
    {
        return std::get<T>(GetProperty(property));
    }

    // Asserts, and makes the evaluation fail, if the value does not have the type of the pin.
    void SetOutput(std::uint32_t output, GraphValue value);

    // What was given to GraphProgram::Evaluate: T must be its exact type. nullptr if nothing was given.
    template <class T>
    T* GetUserData() const noexcept
    {
        return static_cast<T*>(m_userData);
    }

private:
    friend class GraphProgram;

    NodeEvaluationContext(const GraphProgram& program, GraphProgramState& state, void* userData) noexcept;

    const GraphProgram* m_program;
    GraphProgramState* m_state;
    void* m_userData;
    std::uint32_t m_step = 0; // Node being evaluated, in the order of the program.
    bool m_hasFailed = false;
};

} // namespace reality::core
