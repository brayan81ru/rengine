#pragma once

#include <RealityCore/NodeGraph/GraphValueType.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::core
{

// Reflected form of a named GraphValue. A reader rejects any other combination of members, so that each value has a
// single representation.
struct NodeValueData
{
    std::string m_name; // Of the property or input.
    GraphValueType m_type = GraphValueType::None;
    std::int64_t m_integer = 0; // Int, and Bool as 0 or 1.
    // Exactly the components of the floating point types, all finite; x, y, z, w for Quat. A float survives the
    // round trip through double.
    std::vector<double> m_numbers;
    std::string m_text; // String.
    std::vector<std::uint8_t> m_object; // GraphObject::m_archive. Its content is checked by whoever loads it.
};

} // namespace reality::core
