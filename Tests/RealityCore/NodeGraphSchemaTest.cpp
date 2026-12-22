#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeImplementationRegistry.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <memory>

using namespace reality::core;

namespace
{

NodeType MakeNode(std::string name, std::vector<PinDesc> inputs = {}, std::vector<PinDesc> outputs = {})
{
    NodeType type;
    type.m_name = std::move(name);
    type.m_inputs = std::move(inputs);
    type.m_outputs = std::move(outputs);
    return type;
}

// A pin without a constant.
PinDesc Plain(std::string name, PinTypeId type)
{
    return PinDesc{std::move(name), type, PinCapacity::Single, {}};
}

} // namespace

TEST_CASE("NodeGraphSchema: descriptions that break a rule are not registered")
{
    const ScopedAssertRecorder recorder;
    NodeGraphSchema schema;
    const PinTypeId number = PinTypeId::FromName("Number");
    const PinTypeId text = PinTypeId::FromName("Text");
    const PinTypeId flow = PinTypeId::FromName("Exec");

    CHECK(schema.AddPinType({"Number", PinKind::Value, GraphValueType::Float}));
    CHECK(schema.AddPinType({"Text", PinKind::Value, GraphValueType::String}));
    CHECK(schema.AddPinType({"Exec", PinKind::Flow, GraphValueType::None}));
    CHECK_FALSE(schema.AddPinType({"Number", PinKind::Value, GraphValueType::Float}));
    CHECK_FALSE(schema.AddPinType({"", PinKind::Value, GraphValueType::Float}));
    CHECK_FALSE(schema.AddPinType({"Other", PinKind::Flow, GraphValueType::Float}));

    CHECK_FALSE(schema.AddConversion({number, number, nullptr}));
    CHECK_FALSE(schema.AddConversion({number, flow, nullptr}));
    CHECK_FALSE(schema.AddConversion({number, PinTypeId::FromName("Missing"), nullptr}));
    CHECK_FALSE(schema.AddConversion({number, text, nullptr})); // Different value types need a function.
    const PinConversion toText{number, text, [](const GraphValue&) { return GraphValue(std::string()); }};
    CHECK(schema.AddConversion(toText));
    CHECK_FALSE(schema.AddConversion(toText));

    CHECK(schema.AddNodeType(MakeNode("A", {{"In", number, PinCapacity::Single, 0.0f}})));
    CHECK_FALSE(schema.AddNodeType(MakeNode("A")));
    CHECK_FALSE(schema.AddNodeType(MakeNode("")));
    CHECK_FALSE(schema.AddNodeType(MakeNode("B", {{"In", number, PinCapacity::Single, 0.0}}))); // Double.
    CHECK_FALSE(schema.AddNodeType(MakeNode("B", {Plain("In", PinTypeId::FromName("Missing"))})));
    CHECK_FALSE(schema.AddNodeType(MakeNode("B", {Plain("", flow)})));
    CHECK_FALSE(schema.AddNodeType(MakeNode("B", {}, {Plain("Out", flow), Plain("Out", flow)})));
    NodeType noVersion = MakeNode("B");
    noVersion.m_version = 0;
    CHECK_FALSE(schema.AddNodeType(noVersion));
    CHECK(schema.AddNodeType(MakeNode("Run", {Plain("In", flow)}, {Plain("In", flow)})));
    CHECK(recorder.GetCount() == 15);

    schema.Freeze();
    CHECK(schema.IsFrozen());
    CHECK_FALSE(schema.AddPinType({"Late", PinKind::Value, GraphValueType::None}));
    CHECK_FALSE(schema.AddNodeType(MakeNode("Late")));

    CHECK(schema.FindPinType(number)->m_name == "Number");
    CHECK(schema.FindPinType(PinTypeId{}) == nullptr);
    CHECK(schema.IsCompatible(number, number));
    CHECK(schema.IsCompatible(number, text));
    CHECK_FALSE(schema.IsCompatible(text, number));
    CHECK_FALSE(schema.FindNodeType("A")->m_isFlowNode);
    CHECK(schema.FindNodeType("Run")->m_isFlowNode);
    CHECK(schema.FindNodeType("B") == nullptr);
    CHECK(schema.FindNodeType("A")->FindInput("In") == 0u);
    CHECK_FALSE(schema.FindNodeType("A")->FindOutput("In").has_value());
    CHECK_FALSE(schema.FindNodeType("A")->FindProperty("In").has_value());
    REQUIRE(schema.GetNodeTypes().size() == 2);
    CHECK(schema.GetNodeTypes()[0]->m_name == "A");
}
