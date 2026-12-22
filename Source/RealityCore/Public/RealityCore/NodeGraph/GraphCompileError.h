#pragma once

#include <RealityCore/NodeGraph/GraphCompileResult.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <string>

namespace reality::core
{

// The first problem found when compiling a graph, for the message to the user.
struct GraphCompileError
{
    GraphCompileResult m_result = GraphCompileResult::Success;
    NodeId m_node; // No node if the problem is not in one.
    std::string m_message; // In English: names of the node type and pin, or the message of NodeEmitContext::Fail.
};

} // namespace reality::core
