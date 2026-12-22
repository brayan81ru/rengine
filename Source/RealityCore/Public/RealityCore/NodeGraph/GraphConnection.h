#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <compare>
#include <cstdint>

namespace reality::core
{

// From an output to an input. The pins are indices in NodeType::m_outputs and NodeType::m_inputs.
// The order of the members is the order in which NodeGraph keeps its connections: by input.
struct GraphConnection
{
    NodeId m_toNode;
    std::uint32_t m_input = 0;
    NodeId m_fromNode;
    std::uint32_t m_output = 0;

    friend constexpr auto operator<=>(const GraphConnection&, const GraphConnection&) noexcept = default;
};

} // namespace reality::core
