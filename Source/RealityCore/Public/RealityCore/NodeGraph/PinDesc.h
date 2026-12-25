#pragma once

#include <RealityCore/Reflection/Metadata.h>
#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/PinCapacity.h>
#include <RealityCore/NodeGraph/PinTypeId.h>

#include <string>

namespace reality::core
{

// An input or output of a NodeType.
struct PinDesc
{
    std::string m_name{}; // Stored in files. Unique among the inputs, or among the outputs, of the node.
    PinTypeId m_type{};

    // The usual choices: Single for value inputs and for the execution outputs of a script; Multiple for value
    // outputs, for execution inputs and for both ends of a state.
    PinCapacity m_capacity = PinCapacity::Single;

    // Inputs only: constant while it is not connected. Must have the value type of the pin type.
    GraphValue m_defaultValue{};

    Metadata m_metadata{}; // For tools, with the keys of NodeMetadata and PropertyMetadata.
};

} // namespace reality::core
