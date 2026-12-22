#pragma once

#include <RealityCore/NodeGraph/GraphProgram.h>
#include <RealityCore/NodeGraph/GraphValueType.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace reality::core
{

// The flat form of a compiled graph. Values live in two arrays: the constants, in the program, and the slots, in the
// state of each execution.
struct GraphProgram::Impl
{
    struct Source
    {
        std::uint32_t m_index = 0;
        bool m_isConstant = false;
    };

    struct Range
    {
        std::uint32_t m_first = 0;
        std::uint32_t m_count = 0;
    };

    struct Conversion
    {
        GraphValue (*m_convert)(const GraphValue& value) = nullptr;
        std::uint32_t m_from = 0; // Slot.
        std::uint32_t m_to = 0;   // Slot.
        GraphValueType m_type = GraphValueType::None;
    };

    struct Step
    {
        NodeId m_node;
        const INodeEvaluator* m_evaluator = nullptr;
        Range m_inputs;      // In m_inputs: a range of m_sources for each pin.
        Range m_properties;  // In m_constants.
        Range m_outputs;     // Slots, and their types in m_slotTypes.
        Range m_conversions; // In m_conversions.
    };

    std::vector<Step> m_steps;
    std::vector<Range> m_inputs;
    std::vector<Source> m_sources;
    std::vector<Conversion> m_conversions;
    std::vector<GraphValue> m_constants;
    std::vector<GraphValueType> m_slotTypes;                // One for each slot.
    std::vector<std::pair<NodeId, std::uint32_t>> m_byNode; // Node and step, sorted.
};

} // namespace reality::core
