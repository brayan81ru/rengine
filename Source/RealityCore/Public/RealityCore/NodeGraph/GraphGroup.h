#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::core
{

// A frame with a name around some nodes, for whoever reads the graph. Its rectangle is not stored: it is the one of its
// nodes.
struct GraphGroup
{
    std::uint32_t m_id = 0; // Not zero, and unique among the groups of the graph.
    std::string m_name{};
    glm::vec3 m_color{0.35f}; // As it is shown, sRGB from 0 to 1.
    std::vector<NodeId> m_nodes{}; // Not empty, by increasing id. A node is in one group at most.

    friend bool operator==(const GraphGroup&, const GraphGroup&) = default;
};

} // namespace reality::core
