#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <string>

namespace reality::editor
{

// Something that the canvas shows on a node: a red or yellow border and, with the cursor over it, the message.
struct GraphNodeNote
{
    core::NodeId m_node{}; // Of the graph.
    bool m_isError = true; // Otherwise, a warning.
    std::string m_message{};
};

} // namespace reality::editor
