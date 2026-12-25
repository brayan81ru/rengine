#pragma once

#include <RealityCore/Reflection/Metadata.h>
#include <RealityCore/NodeGraph/GraphValue.h>

#include <string>

namespace reality::core
{

// A setting of a node that cannot be connected: the path of a texture, the name of a parameter, a curve.
struct NodePropertyDesc
{
    std::string m_name{}; // Stored in files. Unique in the node.
    GraphValue m_defaultValue{}; // It also fixes the value type of the property.
    Metadata m_metadata{}; // For tools, with the keys of PropertyMetadata.
    // Of a GraphObject: the reflected name of what it holds, such as "CurveFloat". Empty: tools cannot edit it.
    std::string m_objectType{};
};

} // namespace reality::core
