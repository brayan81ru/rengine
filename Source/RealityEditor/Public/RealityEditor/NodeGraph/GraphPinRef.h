#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>

namespace reality::editor
{

// A pin of a graph.
struct GraphPinRef
{
    core::NodeId m_node{};
    std::uint32_t m_pin = 0; // Index among the inputs, or among the outputs, of its node type.
    bool m_isOutput = false;

    friend bool operator==(const GraphPinRef&, const GraphPinRef&) = default;
};

} // namespace reality::editor
