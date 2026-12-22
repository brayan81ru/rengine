#pragma once

#include <RealityCore/NodeGraph/GraphValueType.h>
#include <RealityCore/NodeGraph/PinKind.h>

#include <string>

namespace reality::core
{

// Type of a pin, defined by each user of the graphs: "Float" or "Texture2D" for materials, "Exec" or "Entity" for
// scripts. Two pin types may share the same values and still be incompatible: "Color" and "Position".
struct PinType
{
    std::string m_name; // Unique in the schema.
    PinKind m_kind = PinKind::Value;

    // Of the constants of an unconnected input. None if it has no constants, as a texture: such an input has to be
    // connected, unless its node handles the lack of it. Always None for Flow.
    GraphValueType m_valueType = GraphValueType::None;
};

} // namespace reality::core
