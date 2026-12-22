#pragma once

#include <cstdint>

namespace reality::core
{

enum class GraphLoadResult : std::uint8_t
{
    Success,
    InvalidNodeId, // Zero, repeated, out of order or not below m_nextNodeId.
    UnknownNodeType,
    NewerNodeType, // Written with a newer version of the node type. Also a version 0.
    UnknownProperty, // Not in the node type, or repeated.
    UnknownPin, // As above. Also in a connection.
    InvalidValue, // Of another type, or not a valid NodeValueData.
    InvalidConnection, // Rejected by NodeGraph::Connect, or with a node that does not exist.
};

} // namespace reality::core
