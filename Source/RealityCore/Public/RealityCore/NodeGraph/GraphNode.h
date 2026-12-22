#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <vector>

namespace reality::core
{

struct NodeType;

// A node of a NodeGraph, which owns it and is the only one that modifies it.
struct GraphNode
{
    NodeId m_id;
    const NodeType* m_type = nullptr; // Never null in a graph. Owned by the schema.
    std::vector<GraphValue> m_properties; // One for each NodeType::m_properties.
    std::vector<GraphValue> m_inputValues; // One for each NodeType::m_inputs. Kept, but unused, while connected.
    glm::vec2 m_position{0.0f}; // In the canvas of an editor. It never affects the result of the graph.
};

} // namespace reality::core
