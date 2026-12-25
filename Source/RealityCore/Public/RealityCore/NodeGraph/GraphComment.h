#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <string>

namespace reality::core
{

// A note on the canvas of a graph.
struct GraphComment
{
    std::uint32_t m_id = 0; // Not zero, and unique among the comments of the graph.
    std::string m_text{}; // UTF-8. It may have several lines.
    glm::vec2 m_position{0.0f}; // Top left corner, in the units of GraphNode::m_position. Finite.
    glm::vec2 m_size{240.0f, 80.0f}; // Positive.

    friend bool operator==(const GraphComment&, const GraphComment&) = default;
};

} // namespace reality::core
