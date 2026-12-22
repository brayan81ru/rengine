#include "TestGraphSchema.h"

#include <RealityCore/NodeGraph/NodeGraphData.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace reality::core;

namespace
{

PinDesc Pin(std::string name, std::string_view type, GraphValue value = {}, PinCapacity capacity = PinCapacity::Single)
{
    return PinDesc{std::move(name), PinTypeId::FromName(type), capacity, std::move(value)};
}

PinDesc Out(std::string name, std::string_view type, PinCapacity capacity = PinCapacity::Multiple)
{
    return Pin(std::move(name), type, {}, capacity);
}

PinDesc In(std::string name, std::string_view type, GraphValue value = {})
{
    return Pin(std::move(name), type, std::move(value));
}

// Version 1 of "Upgraded" called its input "Amount".
void UpgradeAmount(NodeGraphData& graph, std::size_t nodeIndex, std::uint32_t)
{
    NodeData& node = graph.m_nodes[nodeIndex];
    for (NodeValueData& value : node.m_inputValues)
    {
        if (value.m_name == "Amount")
        {
            value.m_name = "Value";
        }
    }
    for (ConnectionData& connection : graph.m_connections)
    {
        if (connection.m_toNode == node.m_id && connection.m_input == "Amount")
        {
            connection.m_input = "Value";
        }
    }
}

std::unique_ptr<NodeGraphSchema> MakeSchema()
{
    auto schema = std::make_unique<NodeGraphSchema>();
    schema->AddPinType({"Bool", PinKind::Value, GraphValueType::Bool});
    schema->AddPinType({"Int", PinKind::Value, GraphValueType::Int});
    schema->AddPinType({"Float", PinKind::Value, GraphValueType::Float});
    schema->AddPinType({"Vec3", PinKind::Value, GraphValueType::Vec3});
    schema->AddPinType({"Color", PinKind::Value, GraphValueType::Vec3});
    schema->AddPinType({"String", PinKind::Value, GraphValueType::String});
    schema->AddPinType({"Texture", PinKind::Value, GraphValueType::None});
    schema->AddPinType({"Exec", PinKind::Flow, GraphValueType::None});

    schema->AddConversion({PinTypeId::FromName("Float"), PinTypeId::FromName("Vec3"),
                           [](const GraphValue& value) { return GraphValue(glm::vec3(std::get<float>(value))); }});
    schema->AddConversion({PinTypeId::FromName("Int"), PinTypeId::FromName("Float"), [](const GraphValue& value) {
                               return GraphValue(static_cast<float>(std::get<std::int64_t>(value)));
                           }});
    schema->AddConversion({PinTypeId::FromName("Vec3"), PinTypeId::FromName("Color"), nullptr});

    const auto add = [&schema](std::string name, std::vector<PinDesc> inputs, std::vector<PinDesc> outputs,
                               std::vector<NodePropertyDesc> properties = {})
    {
        NodeType type;
        type.m_name = std::move(name);
        type.m_inputs = std::move(inputs);
        type.m_outputs = std::move(outputs);
        type.m_properties = std::move(properties);
        schema->AddNodeType(std::move(type));
    };

    add("Const.Float", {}, {Out("Value", "Float")}, {{"Value", 1.0f}});
    add("Const.Int", {}, {Out("Value", "Int")}, {{"Value", std::int64_t{2}}});
    add("Const.Vec3", {}, {Out("Value", "Vec3")}, {{"Value", glm::vec3(1.0f, 2.0f, 3.0f)}});
    add("Add.Float", {In("A", "Float", 0.0f), In("B", "Float", 0.0f)}, {Out("Result", "Float")});
    add("Sum.Float", {Pin("Values", "Float", 0.0f, PinCapacity::Multiple)}, {Out("Result", "Float")});
    add("Scale.Vec3", {In("Vector", "Vec3", glm::vec3(1.0f)), In("Scale", "Float", 1.0f)}, {Out("Result", "Vec3")});
    add("Output.Float", {In("Value", "Float", 0.0f)}, {});
    add("Output.Color", {In("Value", "Color", glm::vec3(0.0f))}, {});
    add("Text", {}, {Out("Text", "String")}, {{"Text", std::string("a")}});
    add("Texture", {}, {Out("Texture", "Texture")}, {{"Path", std::string()}});
    add("Sample", {In("Texture", "Texture")}, {Out("Color", "Vec3")});
    add("Single.Float", {}, {Out("Value", "Float", PinCapacity::Single)});
    add("Settings", {}, {},
        {{"Flag", false},
         {"Count", std::int64_t{0}},
         {"Ratio", 0.0},
         {"Offset", glm::vec2(0.0f)},
         {"Tint", glm::vec4(0.0f)},
         {"Position", glm::dvec3(0.0)},
         {"Rotation", glm::quat::wxyz(1.0f, 0.0f, 0.0f, 0.0f)},
         {"Curve", GraphObject{}}});

    const PinDesc execIn = Pin("In", "Exec", {}, PinCapacity::Multiple);
    add("Flow.Start", {}, {Out("Then", "Exec", PinCapacity::Single)});
    add("Flow.Print", {execIn, In("Value", "Float", 0.0f)}, {Out("Then", "Exec", PinCapacity::Single)});
    add("Flow.Read", {execIn}, {Out("Then", "Exec", PinCapacity::Single), Out("Result", "Float")});
    add("Flow.Branch", {execIn, In("Condition", "Bool", false)},
        {Out("True", "Exec", PinCapacity::Single), Out("False", "Exec", PinCapacity::Single)});

    NodeType upgraded;
    upgraded.m_name = "Upgraded";
    upgraded.m_inputs = {In("Value", "Float", 0.0f)};
    upgraded.m_outputs = {Out("Result", "Float")};
    upgraded.m_version = 2;
    upgraded.m_upgrade = &UpgradeAmount;
    schema->AddNodeType(std::move(upgraded));

    schema->Freeze();
    return schema;
}

} // namespace

const NodeGraphSchema& TestGraphSchema::Get()
{
    static const std::unique_ptr<NodeGraphSchema> schema = MakeSchema();
    return *schema;
}

NodeId TestGraphSchema::Add(NodeGraph& graph, std::string_view type)
{
    return graph.AddNode(*Get().FindNodeType(type));
}

GraphEditResult TestGraphSchema::Connect(NodeGraph& graph, NodeId from, std::string_view output, NodeId to,
                                         std::string_view input)
{
    return graph.Connect({to, graph.FindNode(to)->m_type->FindInput(input).value(), from,
                          graph.FindNode(from)->m_type->FindOutput(output).value()});
}
