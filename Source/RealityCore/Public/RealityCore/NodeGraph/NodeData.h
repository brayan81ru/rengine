#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/NodeValueData.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::core
{

// Reflected form of a GraphNode.
struct NodeData
{
    std::uint32_t m_id = 0;
    std::string m_type; // NodeType::m_name.
    std::uint32_t m_typeVersion = 0; // NodeType::m_version when it was written.
    glm::vec2 m_position{0.0f};
    // All of them, defaults included, so that a later change of a default does not alter stored graphs.
    // Pins without constants are left out.
    std::vector<NodeValueData> m_properties;
    std::vector<NodeValueData> m_inputValues;
};

} // namespace reality::core
