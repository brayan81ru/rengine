#pragma once

#include <RealityCore/NodeGraph/GraphEditResult.h>
#include <RealityCore/NodeGraph/GraphLoadResult.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <string>

namespace reality::core
{

// The first problem found in a NodeGraphData, for the message to the user.
struct GraphLoadError
{
    GraphLoadResult m_result = GraphLoadResult::Success;
    GraphEditResult m_connectResult = GraphEditResult::Success; // Reason of InvalidConnection.
    NodeId m_node; // For a connection, the one that receives it.
    std::string m_name; // Of the node type, property or pin.
};

} // namespace reality::core
