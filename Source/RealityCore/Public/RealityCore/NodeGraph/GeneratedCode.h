#pragma once

#include <RealityCore/NodeGraph/GeneratedLine.h>

#include <vector>

namespace reality::core
{

// Result of a GraphCodeSession: fragments, never a whole file. The owner of the language places them in its own
// template, and so decides what the graph cannot change: the cooker puts the body in the surface function of the
// shader base, and the script compiler in a method of a class.
struct GeneratedCode
{
    std::vector<GeneratedLine> m_prelude; // Outside the function, in the order in which it was first requested.
    std::vector<GeneratedLine> m_body; // Inside it.
};

} // namespace reality::core
