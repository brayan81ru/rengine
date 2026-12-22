#pragma once

#include <RealityCore/NodeGraph/NodeId.h>

#include <string>

namespace reality::core
{

struct GeneratedLine
{
    std::string m_text; // With its indentation and without a line break.
    NodeId m_node; // The one that wrote it: to show compiler errors, and for breakpoints. May be no node.
};

} // namespace reality::core
