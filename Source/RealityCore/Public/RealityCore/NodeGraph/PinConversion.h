#pragma once

#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/PinTypeId.h>

namespace reality::core
{

// Lets an output of one type connect to an input of another, as "Float" to "Vec3". Conversions do not chain.
struct PinConversion
{
    PinTypeId m_from;
    PinTypeId m_to;

    // For GraphProgram; code generators ask ICodeLanguage instead. It must be a pure function that returns the value
    // type of m_to. Null keeps the value as it is, which requires both pin types to have the same value type.
    GraphValue (*m_convert)(const GraphValue& value) = nullptr;
};

} // namespace reality::core
