#pragma once

#include <cstdint>
#include <string>

namespace reality::core
{

// Reflected form of a GraphConnection. Pins go by name, so that reordering them does not break stored graphs.
struct ConnectionData
{
    std::uint32_t m_fromNode = 0;
    std::string m_output;
    std::uint32_t m_toNode = 0;
    std::string m_input;
};

} // namespace reality::core
