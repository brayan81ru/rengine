#include <RealityCore/NodeGraph/NodeGraph.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include "GraphConnectionRules.h"

#include <algorithm>
#include <tuple>
#include <unordered_set>
#include <utility>

namespace reality::core
{
namespace
{

template <class Nodes>
auto* FindIn(Nodes& nodes, NodeId id) noexcept
{
    const auto found = std::lower_bound(nodes.begin(), nodes.end(), id,
                                        [](const GraphNode& node, NodeId value) { return node.m_id < value; });
    return found != nodes.end() && found->m_id == id ? &*found : nullptr;
}

// Whether target feeds node, directly or not, through value connections.
bool IsUpstream(const NodeGraph& graph, NodeId target, NodeId node)
{
    std::vector<NodeId> pending{node};
    std::unordered_set<std::uint32_t> visited{node.m_value};
    while (!pending.empty())
    {
        const GraphNode& current = *graph.FindNode(pending.back());
        pending.pop_back();
        const std::vector<PinDesc>& inputs = current.m_type->m_inputs;
        for (std::uint32_t input = 0; input < inputs.size(); ++input)
        {
            if (graph.GetSchema().FindPinType(inputs[input].m_type)->m_kind != PinKind::Value)
            {
                continue;
            }
            for (const GraphConnection& connection : graph.GetIncoming(current.m_id, input))
            {
                if (connection.m_fromNode == target)
                {
                    return true;
                }
                if (visited.insert(connection.m_fromNode.m_value).second)
                {
                    pending.push_back(connection.m_fromNode);
                }
            }
        }
    }
    return false;
}

} // namespace

NodeId NodeGraph::AddNode(const NodeType& type, const glm::vec2& position)
{
    const bool isOfSchema = m_schema->IsFrozen() && m_schema->FindNodeType(type.m_name) == &type;
    REALITY_ASSERT_MSG(isOfSchema, "The node type is not from the frozen schema of the graph");
    if (!isOfSchema || m_nextNodeId == 0)
    {
        return {};
    }

    GraphNode node;
    node.m_id = NodeId{m_nextNodeId};
    node.m_type = &type;
    node.m_position = position;
    node.m_properties.reserve(type.m_properties.size());
    for (const NodePropertyDesc& property : type.m_properties)
    {
        node.m_properties.push_back(property.m_defaultValue);
    }
    node.m_inputValues.reserve(type.m_inputs.size());
    for (const PinDesc& input : type.m_inputs)
    {
        node.m_inputValues.push_back(input.m_defaultValue);
    }
    m_nodes.push_back(std::move(node));
    ++m_nextNodeId; // Wraps to zero after the last id.
    return m_nodes.back().m_id;
}

GraphEditResult NodeGraph::RemoveNode(NodeId node)
{
    GraphNode* const found = FindIn(m_nodes, node);
    if (found == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    m_nodes.erase(m_nodes.begin() + (found - m_nodes.data()));
    std::erase_if(m_connections, [node](const GraphConnection& connection)
                  { return connection.m_fromNode == node || connection.m_toNode == node; });
    return GraphEditResult::Success;
}

GraphEditResult NodeGraph::SetProperty(NodeId node, std::uint32_t property, GraphValue value)
{
    GraphNode* const found = FindIn(m_nodes, node);
    if (found == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    if (property >= found->m_properties.size())
    {
        return GraphEditResult::UnknownPin;
    }
    if (value.index() != found->m_type->m_properties[property].m_defaultValue.index())
    {
        return GraphEditResult::IncompatibleTypes;
    }
    found->m_properties[property] = std::move(value);
    return GraphEditResult::Success;
}

GraphEditResult NodeGraph::SetInputValue(NodeId node, std::uint32_t input, GraphValue value)
{
    GraphNode* const found = FindIn(m_nodes, node);
    if (found == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    if (input >= found->m_inputValues.size())
    {
        return GraphEditResult::UnknownPin;
    }
    if (value.index() != found->m_type->m_inputs[input].m_defaultValue.index())
    {
        return GraphEditResult::IncompatibleTypes;
    }
    found->m_inputValues[input] = std::move(value);
    return GraphEditResult::Success;
}

GraphEditResult NodeGraph::SetPosition(NodeId node, const glm::vec2& position)
{
    GraphNode* const found = FindIn(m_nodes, node);
    if (found == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    found->m_position = position;
    return GraphEditResult::Success;
}

GraphEditResult NodeGraph::CanConnect(const GraphConnection& connection) const
{
    const GraphNode* const from = FindNode(connection.m_fromNode);
    const GraphNode* const to = FindNode(connection.m_toNode);
    if (from == nullptr || to == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    const GraphEditResult pins = GraphConnectionRules::CheckPinsExist(*from, *to, connection);
    if (pins != GraphEditResult::Success)
    {
        return pins;
    }
    if (std::binary_search(m_connections.begin(), m_connections.end(), connection))
    {
        return GraphEditResult::AlreadyConnected;
    }
    if (!GraphConnectionRules::AreCompatible(*m_schema, *from, *to, connection))
    {
        return GraphEditResult::IncompatibleTypes;
    }

    const PinDesc& output = from->m_type->m_outputs[connection.m_output];
    const PinDesc& input = to->m_type->m_inputs[connection.m_input];
    if (input.m_capacity == PinCapacity::Single && !GetIncoming(connection.m_toNode, connection.m_input).empty())
    {
        return GraphEditResult::PinOccupied;
    }
    if (output.m_capacity == PinCapacity::Single &&
        std::any_of(m_connections.begin(), m_connections.end(),
                    [&connection](const GraphConnection& other) {
                        return other.m_fromNode == connection.m_fromNode && other.m_output == connection.m_output;
                    }))
    {
        return GraphEditResult::PinOccupied;
    }
    if (m_schema->FindPinType(input.m_type)->m_kind == PinKind::Value &&
        (connection.m_fromNode == connection.m_toNode ||
         IsUpstream(*this, connection.m_toNode, connection.m_fromNode)))
    {
        return GraphEditResult::WouldCreateCycle;
    }
    return GraphEditResult::Success;
}

GraphEditResult NodeGraph::Connect(const GraphConnection& connection)
{
    const GraphEditResult result = CanConnect(connection);
    if (result == GraphEditResult::Success)
    {
        m_connections.insert(std::upper_bound(m_connections.begin(), m_connections.end(), connection), connection);
    }
    return result;
}

GraphEditResult NodeGraph::Disconnect(const GraphConnection& connection)
{
    if (FindNode(connection.m_fromNode) == nullptr || FindNode(connection.m_toNode) == nullptr)
    {
        return GraphEditResult::UnknownNode;
    }
    const GraphEditResult pins = GraphConnectionRules::CheckPinsExist(
        *FindNode(connection.m_fromNode), *FindNode(connection.m_toNode), connection);
    if (pins != GraphEditResult::Success)
    {
        return pins;
    }
    const auto found = std::lower_bound(m_connections.begin(), m_connections.end(), connection);
    if (found == m_connections.end() || *found != connection)
    {
        return GraphEditResult::NotConnected;
    }
    m_connections.erase(found);
    return GraphEditResult::Success;
}

const GraphNode* NodeGraph::FindNode(NodeId node) const noexcept
{
    return FindIn(m_nodes, node);
}

std::span<const GraphConnection> NodeGraph::GetIncoming(NodeId node, std::uint32_t input) const noexcept
{
    using InputKey = std::pair<NodeId, std::uint32_t>;
    const InputKey wanted(node, input);
    const auto keyOf = [](const GraphConnection& other) { return InputKey(other.m_toNode, other.m_input); };
    const auto first = std::partition_point(m_connections.begin(), m_connections.end(),
                                            [&](const GraphConnection& other) { return keyOf(other) < wanted; });
    const auto last = std::partition_point(first, m_connections.end(),
                                           [&](const GraphConnection& other) { return keyOf(other) == wanted; });
    return std::span<const GraphConnection>(m_connections)
        .subspan(static_cast<std::size_t>(first - m_connections.begin()), static_cast<std::size_t>(last - first));
}

std::vector<GraphConnection> NodeGraph::GetOutgoing(NodeId node, std::uint32_t output) const
{
    std::vector<GraphConnection> outgoing;
    for (const GraphConnection& connection : m_connections)
    {
        if (connection.m_fromNode == node && connection.m_output == output)
        {
            outgoing.push_back(connection);
        }
    }
    return outgoing;
}

} // namespace reality::core
