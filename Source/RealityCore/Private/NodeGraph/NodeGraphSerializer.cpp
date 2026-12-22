#include <RealityCore/NodeGraph/NodeGraphSerializer.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphTopology.h>
#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include "GraphConnectionRules.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace reality::core
{
namespace
{

NodeValueData ToData(std::string_view name, const GraphValue& value)
{
    NodeValueData data;
    data.m_name = name;
    data.m_type = GetGraphValueType(value);
    std::visit(
        [&data](const auto& held)
        {
            using T = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::int64_t>)
            {
                data.m_integer = static_cast<std::int64_t>(held);
            }
            else if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>)
            {
                data.m_numbers = {static_cast<double>(held)};
            }
            else if constexpr (std::is_same_v<T, glm::vec2>)
            {
                data.m_numbers = {held.x, held.y};
            }
            else if constexpr (std::is_same_v<T, glm::vec3> || std::is_same_v<T, glm::dvec3>)
            {
                data.m_numbers = {held.x, held.y, held.z};
            }
            else if constexpr (std::is_same_v<T, glm::vec4> || std::is_same_v<T, glm::quat>)
            {
                data.m_numbers = {held.x, held.y, held.z, held.w};
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                data.m_text = held;
            }
            else if constexpr (std::is_same_v<T, GraphObject>)
            {
                data.m_object = held.m_archive;
            }
        },
        value);
    return data;
}

// Finite numbers, and, for the float types, only those that are exactly a float.
bool AreNumbers(const std::vector<double>& numbers, std::size_t count, bool areFloats)
{
    return numbers.size() == count && std::all_of(numbers.begin(), numbers.end(), [areFloats](double number) {
               constexpr double kMaxFloat = std::numeric_limits<float>::max();
               return std::isfinite(number) &&
                      (!areFloats || (std::abs(number) <= kMaxFloat &&
                                      static_cast<double>(static_cast<float>(number)) == number));
           });
}

// Empty result if the members do not form the only representation of a value. The strings are moved out.
std::optional<GraphValue> ToValue(NodeValueData& data)
{
    const bool isInteger = data.m_type == GraphValueType::Bool || data.m_type == GraphValueType::Int;
    std::size_t numberCount = 0;
    switch (data.m_type)
    {
    case GraphValueType::Float:
    case GraphValueType::Double: numberCount = 1; break;
    case GraphValueType::Vec2: numberCount = 2; break;
    case GraphValueType::Vec3:
    case GraphValueType::DVec3: numberCount = 3; break;
    case GraphValueType::Vec4:
    case GraphValueType::Quat: numberCount = 4; break;
    default: break;
    }
    const bool areFloats = data.m_type != GraphValueType::Double && data.m_type != GraphValueType::DVec3;
    if ((!isInteger && data.m_integer != 0) || !AreNumbers(data.m_numbers, numberCount, areFloats) ||
        (data.m_type != GraphValueType::String && !data.m_text.empty()) ||
        (data.m_type != GraphValueType::Object && !data.m_object.empty()))
    {
        return std::nullopt;
    }

    const std::vector<double>& n = data.m_numbers;
    const auto number = [&n](std::size_t index) { return static_cast<float>(n[index]); };
    switch (data.m_type)
    {
    case GraphValueType::None: return GraphValue{};
    case GraphValueType::Bool:
        if (data.m_integer != 0 && data.m_integer != 1)
        {
            return std::nullopt;
        }
        return GraphValue{data.m_integer == 1};
    case GraphValueType::Int: return GraphValue{data.m_integer};
    case GraphValueType::Float: return GraphValue{number(0)};
    case GraphValueType::Double: return GraphValue{n[0]};
    case GraphValueType::Vec2: return GraphValue{glm::vec2(number(0), number(1))};
    case GraphValueType::Vec3: return GraphValue{glm::vec3(number(0), number(1), number(2))};
    case GraphValueType::Vec4: return GraphValue{glm::vec4(number(0), number(1), number(2), number(3))};
    case GraphValueType::DVec3: return GraphValue{glm::dvec3(n[0], n[1], n[2])};
    case GraphValueType::Quat: return GraphValue{glm::quat::wxyz(number(3), number(0), number(1), number(2))};
    case GraphValueType::String: return GraphValue{std::move(data.m_text)};
    case GraphValueType::Object: return GraphValue{GraphObject{std::move(data.m_object)}};
    }
    return std::nullopt; // A type that does not exist.
}

GraphLoadError MakeError(GraphLoadResult result, std::uint32_t node, std::string name = {},
                         GraphEditResult connectResult = GraphEditResult::Success)
{
    return GraphLoadError{result, connectResult, NodeId{node}, std::move(name)};
}

GraphLoadError UpgradeNodes(NodeGraphData& data, const NodeGraphSchema& schema)
{
    // Upgrades may not add nor remove nodes; the size is read again in each step all the same.
    for (std::size_t index = 0; index < data.m_nodes.size(); ++index)
    {
        const NodeData& node = data.m_nodes[index];
        const NodeType* const type = schema.FindNodeType(node.m_type);
        if (type == nullptr)
        {
            return MakeError(GraphLoadResult::UnknownNodeType, node.m_id, node.m_type);
        }
        const std::uint32_t version = node.m_typeVersion;
        if (version == 0 || version > type->m_version)
        {
            return MakeError(GraphLoadResult::NewerNodeType, node.m_id, node.m_type);
        }
        if (version < type->m_version && type->m_upgrade != nullptr)
        {
            type->m_upgrade(data, index, version);
        }
    }
    return {};
}

// Fills node, whose id and type are already set.
GraphLoadError LoadValues(NodeData& data, GraphNode& node, const NodeGraphSchema& schema)
{
    const NodeType& type = *node.m_type;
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

    std::vector<bool> isSet(type.m_properties.size(), false);
    for (NodeValueData& stored : data.m_properties)
    {
        const std::optional<std::uint32_t> property = type.FindProperty(stored.m_name);
        if (!property || isSet[*property])
        {
            return MakeError(GraphLoadResult::UnknownProperty, data.m_id, stored.m_name);
        }
        isSet[*property] = true;
        std::optional<GraphValue> value = ToValue(stored);
        if (!value || value->index() != type.m_properties[*property].m_defaultValue.index())
        {
            return MakeError(GraphLoadResult::InvalidValue, data.m_id, stored.m_name);
        }
        node.m_properties[*property] = std::move(*value);
    }

    isSet.assign(type.m_inputs.size(), false);
    for (NodeValueData& stored : data.m_inputValues)
    {
        const std::optional<std::uint32_t> input = type.FindInput(stored.m_name);
        if (!input || isSet[*input])
        {
            return MakeError(GraphLoadResult::UnknownPin, data.m_id, stored.m_name);
        }
        isSet[*input] = true;
        std::optional<GraphValue> value = ToValue(stored);
        // A pin without constants has none to store.
        const GraphValueType expected = schema.FindPinType(type.m_inputs[*input].m_type)->m_valueType;
        if (!value || expected == GraphValueType::None || GetGraphValueType(*value) != expected)
        {
            return MakeError(GraphLoadResult::InvalidValue, data.m_id, stored.m_name);
        }
        node.m_inputValues[*input] = std::move(*value);
    }
    return {};
}

// The connection that receives a node which is in a cycle. order holds the nodes that could be sorted.
GraphLoadError FindCycle(const NodeGraph& graph, const std::vector<NodeId>& order)
{
    std::set<NodeId> isSorted(order.begin(), order.end());
    std::set<NodeId> visited;
    NodeId current;
    for (const GraphNode& node : graph.GetNodes())
    {
        if (!isSorted.contains(node.m_id))
        {
            current = node.m_id;
            break;
        }
    }

    // Every node left has another one left that feeds it: going backwards ends up repeating one of a cycle.
    while (current)
    {
        const NodeType& type = *graph.FindNode(current)->m_type;
        const bool isRepeated = !visited.insert(current).second;
        NodeId previous;
        for (std::uint32_t input = 0; input < type.m_inputs.size() && !previous; ++input)
        {
            if (graph.GetSchema().FindPinType(type.m_inputs[input].m_type)->m_kind != PinKind::Value)
            {
                continue;
            }
            for (const GraphConnection& connection : graph.GetIncoming(current, input))
            {
                if (!isSorted.contains(connection.m_fromNode))
                {
                    if (isRepeated)
                    {
                        return MakeError(GraphLoadResult::InvalidConnection, current.m_value,
                                         type.m_inputs[input].m_name, GraphEditResult::WouldCreateCycle);
                    }
                    previous = connection.m_fromNode;
                    break;
                }
            }
        }
        current = previous;
    }
    REALITY_ASSERT_MSG(false, "A cycle that cannot be found");
    return MakeError(GraphLoadResult::InvalidConnection, 0, {}, GraphEditResult::WouldCreateCycle);
}

} // namespace

void NodeGraphSerializer::RegisterTypes(TypeRegistry& registry)
{
    EnumBuilder<GraphValueType>(registry, "GraphValueType")
        .Value("None", GraphValueType::None)
        .Value("Bool", GraphValueType::Bool)
        .Value("Int", GraphValueType::Int)
        .Value("Float", GraphValueType::Float)
        .Value("Double", GraphValueType::Double)
        .Value("Vec2", GraphValueType::Vec2)
        .Value("Vec3", GraphValueType::Vec3)
        .Value("Vec4", GraphValueType::Vec4)
        .Value("DVec3", GraphValueType::DVec3)
        .Value("Quat", GraphValueType::Quat)
        .Value("String", GraphValueType::String)
        .Value("Object", GraphValueType::Object);
    TypeBuilder<NodeValueData>(registry, "NodeValueData")
        .Property<&NodeValueData::m_name>("Name")
        .Property<&NodeValueData::m_type>("Type")
        .Property<&NodeValueData::m_integer>("Integer")
        .Property<&NodeValueData::m_numbers>("Numbers")
        .Property<&NodeValueData::m_text>("Text")
        .Property<&NodeValueData::m_object>("Object");
    TypeBuilder<NodeData>(registry, "NodeData")
        .Property<&NodeData::m_id>("Id")
        .Property<&NodeData::m_type>("Type")
        .Property<&NodeData::m_typeVersion>("TypeVersion")
        .Property<&NodeData::m_position>("Position")
        .Property<&NodeData::m_properties>("Properties")
        .Property<&NodeData::m_inputValues>("InputValues");
    TypeBuilder<ConnectionData>(registry, "ConnectionData")
        .Property<&ConnectionData::m_fromNode>("FromNode")
        .Property<&ConnectionData::m_output>("Output")
        .Property<&ConnectionData::m_toNode>("ToNode")
        .Property<&ConnectionData::m_input>("Input");
    TypeBuilder<NodeGraphData>(registry, "NodeGraphData")
        .Property<&NodeGraphData::m_nodes>("Nodes")
        .Property<&NodeGraphData::m_connections>("Connections")
        .Property<&NodeGraphData::m_nextNodeId>("NextNodeId");
}

NodeGraphData NodeGraphSerializer::Save(const NodeGraph& graph)
{
    NodeGraphData data;
    data.m_nextNodeId = graph.m_nextNodeId;
    data.m_nodes.reserve(graph.m_nodes.size());
    for (const GraphNode& node : graph.m_nodes)
    {
        const NodeType& type = *node.m_type;
        NodeData& stored = data.m_nodes.emplace_back();
        stored.m_id = node.m_id.m_value;
        stored.m_type = type.m_name;
        stored.m_typeVersion = type.m_version;
        stored.m_position = node.m_position;
        for (std::size_t index = 0; index < type.m_properties.size(); ++index)
        {
            stored.m_properties.push_back(ToData(type.m_properties[index].m_name, node.m_properties[index]));
        }
        for (std::size_t index = 0; index < type.m_inputs.size(); ++index)
        {
            if (GetGraphValueType(node.m_inputValues[index]) != GraphValueType::None)
            {
                stored.m_inputValues.push_back(ToData(type.m_inputs[index].m_name, node.m_inputValues[index]));
            }
        }
    }
    data.m_connections.reserve(graph.m_connections.size());
    for (const GraphConnection& connection : graph.m_connections)
    {
        const NodeType& from = *graph.FindNode(connection.m_fromNode)->m_type;
        const NodeType& to = *graph.FindNode(connection.m_toNode)->m_type;
        data.m_connections.push_back(ConnectionData{connection.m_fromNode.m_value,
                                                    from.m_outputs[connection.m_output].m_name,
                                                    connection.m_toNode.m_value,
                                                    to.m_inputs[connection.m_input].m_name});
    }
    return data;
}

GraphLoadError NodeGraphSerializer::Load(NodeGraphData data, NodeGraph& graph)
{
    const NodeGraphSchema& schema = graph.GetSchema();
    GraphLoadError error = UpgradeNodes(data, schema);
    if (error.m_result != GraphLoadResult::Success)
    {
        return error;
    }

    NodeGraph loaded(schema);
    loaded.m_nextNodeId = data.m_nextNodeId;
    loaded.m_nodes.reserve(data.m_nodes.size());
    std::uint32_t previousId = 0;
    for (NodeData& stored : data.m_nodes)
    {
        if (stored.m_id <= previousId || (data.m_nextNodeId != 0 && stored.m_id >= data.m_nextNodeId))
        {
            return MakeError(GraphLoadResult::InvalidNodeId, stored.m_id);
        }
        previousId = stored.m_id;

        GraphNode node;
        node.m_id = NodeId{stored.m_id};
        node.m_type = schema.FindNodeType(stored.m_type); // An upgrade may have changed it.
        if (node.m_type == nullptr)
        {
            return MakeError(GraphLoadResult::UnknownNodeType, stored.m_id, stored.m_type);
        }
        node.m_position = stored.m_position;
        error = LoadValues(stored, node, schema);
        if (error.m_result != GraphLoadResult::Success)
        {
            return error;
        }
        loaded.m_nodes.push_back(std::move(node));
    }

    // The checks of NodeGraph::CanConnect in the same order, with sets so that the time is not quadratic.
    std::set<GraphConnection> connections;
    std::set<std::pair<NodeId, std::uint32_t>> usedOutputs;
    for (const ConnectionData& stored : data.m_connections)
    {
        const auto reject = [&stored](GraphEditResult reason, const std::string& name)
        { return MakeError(GraphLoadResult::InvalidConnection, stored.m_toNode, name, reason); };

        const GraphNode* const from = loaded.FindNode(NodeId{stored.m_fromNode});
        const GraphNode* const to = loaded.FindNode(NodeId{stored.m_toNode});
        if (from == nullptr || to == nullptr)
        {
            return reject(GraphEditResult::UnknownNode, {});
        }
        const std::optional<std::uint32_t> output = from->m_type->FindOutput(stored.m_output);
        if (!output)
        {
            return MakeError(GraphLoadResult::UnknownPin, stored.m_toNode, stored.m_output);
        }
        const std::optional<std::uint32_t> input = to->m_type->FindInput(stored.m_input);
        if (!input)
        {
            return MakeError(GraphLoadResult::UnknownPin, stored.m_toNode, stored.m_input);
        }

        const GraphConnection connection{to->m_id, *input, from->m_id, *output};
        if (connections.contains(connection))
        {
            return reject(GraphEditResult::AlreadyConnected, stored.m_input);
        }
        if (!GraphConnectionRules::AreCompatible(schema, *from, *to, connection))
        {
            return reject(GraphEditResult::IncompatibleTypes, stored.m_input);
        }
        const auto sameInput = connections.lower_bound(GraphConnection{to->m_id, *input, NodeId{}, 0});
        const bool isInputTaken = to->m_type->m_inputs[*input].m_capacity == PinCapacity::Single &&
                                  sameInput != connections.end() && sameInput->m_toNode == to->m_id &&
                                  sameInput->m_input == *input;
        const bool isOutputTaken = from->m_type->m_outputs[*output].m_capacity == PinCapacity::Single &&
                                   usedOutputs.contains(std::pair(from->m_id, *output));
        if (isInputTaken || isOutputTaken)
        {
            return reject(GraphEditResult::PinOccupied, stored.m_input);
        }
        connections.insert(connection);
        usedOutputs.emplace(from->m_id, *output);
    }
    loaded.m_connections.assign(connections.begin(), connections.end());

    // Once, at the end: Kahn leaves out the nodes of the cycles and those after them.
    const std::vector<NodeId> order = GraphTopology::Sort(loaded);
    if (order.size() != loaded.m_nodes.size())
    {
        return FindCycle(loaded, order);
    }

    graph = std::move(loaded);
    return {};
}

} // namespace reality::core
