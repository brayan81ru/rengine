#include <RealityCore/NodeGraph/NodeGraphSerializer.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include "TestGraphSchema.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

using namespace reality::core;
using Schema = TestGraphSchema;

namespace
{

std::vector<std::byte> ToBytes(const NodeGraphData& data)
{
    TypeRegistry registry;
    NodeGraphSerializer::RegisterTypes(registry);
    registry.Freeze();
    return ArchiveSerializer(registry).Write(data).value();
}

NodeGraphData FromBytes(const std::vector<std::byte>& bytes)
{
    TypeRegistry registry;
    NodeGraphSerializer::RegisterTypes(registry);
    registry.Freeze();
    NodeGraphData data;
    REQUIRE(ArchiveSerializer(registry).Read(bytes, data) == ArchiveReadResult::Success);
    return data;
}

// Every kind of value, plus connections and positions.
NodeGraph MakeGraph()
{
    NodeGraph graph(Schema::Get());
    const NodeId settings = Schema::Add(graph, "Settings");
    const NodeType& type = *graph.FindNode(settings)->m_type;
    const auto set = [&](const char* name, GraphValue value) {
        CHECK(graph.SetProperty(settings, type.FindProperty(name).value(), std::move(value)) ==
              GraphEditResult::Success);
    };
    set("Flag", true);
    set("Count", std::int64_t{-7});
    set("Ratio", 0.1);
    set("Offset", glm::vec2(1.5f, -0.0f));
    set("Tint", glm::vec4(0.1f, 0.2f, 0.3f, 0.4f));
    set("Position", glm::dvec3(1.0e9, -2.5, 0.125));
    set("Rotation", glm::quat::wxyz(0.5f, -0.5f, 0.5f, -0.5f));
    set("Curve", GraphObject{{1, 2, 255}});

    const NodeId constant = Schema::Add(graph, "Const.Float");
    const NodeId scale = Schema::Add(graph, "Scale.Vec3");
    Schema::Add(graph, "Texture");
    CHECK(graph.SetPosition(constant, {10.0f, -20.0f}) == GraphEditResult::Success);
    CHECK(graph.SetInputValue(scale, 0, glm::vec3(3.0f, 2.0f, 1.0f)) == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, constant, "Value", scale, "Scale") == GraphEditResult::Success);
    return graph;
}

NodeData Node(std::uint32_t id, std::string type, std::uint32_t version = 1)
{
    NodeData node;
    node.m_id = id;
    node.m_type = std::move(type);
    node.m_typeVersion = version;
    return node;
}

NodeValueData Number(std::string name, double value, GraphValueType type = GraphValueType::Float)
{
    NodeValueData data;
    data.m_name = std::move(name);
    data.m_type = type;
    data.m_numbers = {value};
    return data;
}

// Two adders, the first one feeding the second.
NodeGraphData MakeData()
{
    NodeGraphData data;
    data.m_nodes = {Node(1, "Add.Float"), Node(2, "Add.Float")};
    data.m_connections = {{1, "Result", 2, "A"}};
    data.m_nextNodeId = 3;
    return data;
}

// Loads data over a graph with one node, which must stay as it was after a failure.
GraphLoadError LoadOverGraph(NodeGraphData data)
{
    NodeGraph graph(Schema::Get());
    Schema::Add(graph, "Const.Int");
    const std::vector<std::byte> before = ToBytes(NodeGraphSerializer::Save(graph));
    const GraphLoadError error = NodeGraphSerializer::Load(std::move(data), graph);
    if (error.m_result != GraphLoadResult::Success)
    {
        CHECK(ToBytes(NodeGraphSerializer::Save(graph)) == before);
    }
    return error;
}

GraphLoadResult ResultOf(NodeGraphData data)
{
    return LoadOverGraph(std::move(data)).m_result;
}

} // namespace

TEST_CASE("NodeGraphSerializer: a round-trip gives identical bytes")
{
    const NodeGraph original = MakeGraph();
    const std::vector<std::byte> bytes = ToBytes(NodeGraphSerializer::Save(original));

    NodeGraph loaded(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(FromBytes(bytes), loaded).m_result == GraphLoadResult::Success);
    CHECK(ToBytes(NodeGraphSerializer::Save(loaded)) == bytes);
    CHECK(loaded.GetNodes().size() == 4);
    CHECK(loaded.GetConnections().size() == 1);
    CHECK(Schema::Add(loaded, "Const.Float").m_value == 5);
    CHECK(std::get<double>(loaded.GetNodes()[0].m_properties[2]) == 0.1);
    CHECK(std::get<glm::quat>(loaded.GetNodes()[0].m_properties[6]) == glm::quat::wxyz(0.5f, -0.5f, 0.5f, -0.5f));
}

TEST_CASE("NodeGraphSerializer: the order of the edits and of the stored connections does not matter")
{
    const auto build = [](bool isReversed)
    {
        NodeGraph graph(Schema::Get());
        const NodeId first = Schema::Add(graph, "Const.Float");
        const NodeId second = Schema::Add(graph, "Const.Float");
        const NodeId add = Schema::Add(graph, "Add.Float");
        Schema::Connect(graph, isReversed ? second : first, "Value", add, isReversed ? "B" : "A");
        Schema::Connect(graph, isReversed ? first : second, "Value", add, isReversed ? "A" : "B");
        return graph;
    };
    NodeGraphData data = NodeGraphSerializer::Save(build(false));
    const std::vector<std::byte> bytes = ToBytes(data);
    CHECK(ToBytes(NodeGraphSerializer::Save(build(true))) == bytes);

    std::swap(data.m_connections[0], data.m_connections[1]);
    NodeGraph loaded(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(std::move(data), loaded).m_result == GraphLoadResult::Success);
    CHECK(ToBytes(NodeGraphSerializer::Save(loaded)) == bytes);
}

TEST_CASE("NodeGraphSerializer: missing values take their default")
{
    NodeGraph graph(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(MakeData(), graph).m_result == GraphLoadResult::Success);
    CHECK(std::get<float>(graph.GetNodes()[0].m_inputValues[0]) == 0.0f);
}

TEST_CASE("NodeGraphSerializer: an old node is upgraded")
{
    NodeGraphData data;
    data.m_nodes = {Node(1, "Const.Float"), Node(2, "Upgraded", 1), Node(3, "Upgraded", 1)};
    data.m_nodes[2].m_inputValues = {Number("Amount", 2.5)};
    data.m_connections = {{1, "Value", 2, "Amount"}};
    data.m_nextNodeId = 4;

    NodeGraph graph(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(std::move(data), graph).m_result == GraphLoadResult::Success);
    CHECK(graph.GetConnections().size() == 1);
    CHECK(std::get<float>(graph.FindNode(NodeId{3})->m_inputValues[0]) == 2.5f);
    CHECK(NodeGraphSerializer::Save(graph).m_nodes[1].m_typeVersion == 2);
}

TEST_CASE("NodeGraphSerializer: invalid node ids")
{
    const auto withIds = [](std::uint32_t first, std::uint32_t second, std::uint32_t next)
    {
        NodeGraphData data;
        data.m_nodes = {Node(first, "Const.Float"), Node(second, "Const.Float")};
        data.m_nextNodeId = next;
        return ResultOf(std::move(data));
    };
    CHECK(withIds(0, 1, 3) == GraphLoadResult::InvalidNodeId);
    CHECK(withIds(1, 1, 3) == GraphLoadResult::InvalidNodeId);
    CHECK(withIds(2, 1, 3) == GraphLoadResult::InvalidNodeId);
    CHECK(withIds(1, 3, 3) == GraphLoadResult::InvalidNodeId);
    CHECK(withIds(1, 2, 3) == GraphLoadResult::Success);
}

TEST_CASE("NodeGraphSerializer: the ids run out")
{
    constexpr std::uint32_t kLast = std::numeric_limits<std::uint32_t>::max();
    NodeGraphData data;
    data.m_nextNodeId = kLast;
    NodeGraph graph(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(data, graph).m_result == GraphLoadResult::Success);
    CHECK(Schema::Add(graph, "Const.Float").m_value == kLast);
    CHECK_FALSE(Schema::Add(graph, "Const.Float"));
    CHECK(graph.GetNodes().size() == 1);

    const NodeGraphData saved = NodeGraphSerializer::Save(graph);
    CHECK(saved.m_nextNodeId == 0);
    NodeGraph loaded(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(saved, loaded).m_result == GraphLoadResult::Success);
    CHECK_FALSE(Schema::Add(loaded, "Const.Float"));
}

TEST_CASE("NodeGraphSerializer: unknown types, versions, properties and pins")
{
    NodeGraphData data = MakeData();
    data.m_nodes[1].m_type = "Missing";
    CHECK(ResultOf(data) == GraphLoadResult::UnknownNodeType);

    data = MakeData();
    data.m_nodes[1].m_typeVersion = 2;
    CHECK(ResultOf(data) == GraphLoadResult::NewerNodeType);
    data.m_nodes[1].m_typeVersion = 0;
    CHECK(ResultOf(data) == GraphLoadResult::NewerNodeType);

    data = MakeData();
    data.m_nodes[0].m_properties = {Number("Missing", 1.0)};
    const GraphLoadError error = LoadOverGraph(data);
    CHECK(error.m_result == GraphLoadResult::UnknownProperty);
    CHECK(error.m_node.m_value == 1);
    CHECK(error.m_name == "Missing");

    data = MakeData();
    data.m_nodes[0] = Node(1, "Const.Float");
    data.m_nodes[0].m_properties = {Number("Value", 1.0), Number("Value", 1.0)};
    CHECK(ResultOf(data) == GraphLoadResult::UnknownProperty);

    data = MakeData();
    data.m_nodes[0].m_inputValues = {Number("C", 1.0)};
    CHECK(ResultOf(data) == GraphLoadResult::UnknownPin);
    data.m_nodes[0].m_inputValues = {Number("A", 1.0), Number("A", 1.0)};
    CHECK(ResultOf(data) == GraphLoadResult::UnknownPin);

    data = MakeData();
    data.m_connections[0].m_input = "C";
    CHECK(ResultOf(data) == GraphLoadResult::UnknownPin);
    data = MakeData();
    data.m_connections[0].m_output = "C";
    CHECK(ResultOf(data) == GraphLoadResult::UnknownPin);
}

TEST_CASE("NodeGraphSerializer: invalid values")
{
    const auto withInput = [](NodeValueData value)
    {
        NodeGraphData data = MakeData();
        data.m_nodes[0].m_inputValues = {std::move(value)};
        return ResultOf(std::move(data));
    };
    CHECK(withInput(Number("A", 1.0)) == GraphLoadResult::Success);
    CHECK(withInput(Number("A", 1.0, GraphValueType::Double)) == GraphLoadResult::InvalidValue);
    CHECK(withInput(Number("A", std::numeric_limits<double>::infinity())) == GraphLoadResult::InvalidValue);
    CHECK(withInput(Number("A", std::numeric_limits<double>::quiet_NaN())) == GraphLoadResult::InvalidValue);
    CHECK(withInput(Number("A", 0.1)) == GraphLoadResult::InvalidValue); // Not a float.
    CHECK(withInput(Number("A", 1.0e300)) == GraphLoadResult::InvalidValue);
    CHECK(withInput(Number("A", 1.0, static_cast<GraphValueType>(200))) == GraphLoadResult::InvalidValue);

    NodeValueData value = Number("A", 1.0);
    value.m_integer = 1;
    CHECK(withInput(value) == GraphLoadResult::InvalidValue);
    value = Number("A", 1.0);
    value.m_text = "x";
    CHECK(withInput(value) == GraphLoadResult::InvalidValue);
    value = Number("A", 1.0);
    value.m_object = {1};
    CHECK(withInput(value) == GraphLoadResult::InvalidValue);
    value = Number("A", 1.0);
    value.m_numbers.push_back(2.0);
    CHECK(withInput(value) == GraphLoadResult::InvalidValue);

    // A Bool is 0 or 1.
    NodeGraphData data;
    data.m_nodes = {Node(1, "Flow.Branch")};
    data.m_nextNodeId = 2;
    value = {};
    value.m_name = "Condition";
    value.m_type = GraphValueType::Bool;
    value.m_integer = 2;
    data.m_nodes[0].m_inputValues = {value};
    CHECK(ResultOf(data) == GraphLoadResult::InvalidValue);

    // A pin without constants has none to store.
    data.m_nodes = {Node(1, "Sample")};
    value = {};
    value.m_name = "Texture";
    data.m_nodes[0].m_inputValues = {value};
    CHECK(ResultOf(data) == GraphLoadResult::InvalidValue);
}

TEST_CASE("NodeGraphSerializer: invalid connections")
{
    const auto check = [](NodeGraphData data, GraphEditResult reason)
    {
        const GraphLoadError error = LoadOverGraph(std::move(data));
        CHECK(error.m_result == GraphLoadResult::InvalidConnection);
        CHECK(error.m_connectResult == reason);
    };

    NodeGraphData data = MakeData();
    data.m_connections[0].m_fromNode = 9;
    check(data, GraphEditResult::UnknownNode);

    data = MakeData();
    data.m_connections.push_back(data.m_connections[0]);
    check(data, GraphEditResult::AlreadyConnected);

    data = MakeData();
    data.m_nodes[0] = Node(1, "Text");
    data.m_connections[0].m_output = "Text";
    check(data, GraphEditResult::IncompatibleTypes);

    data = MakeData();
    data.m_nodes.push_back(Node(3, "Add.Float"));
    data.m_nextNodeId = 4;
    data.m_connections.push_back({3, "Result", 2, "A"});
    check(data, GraphEditResult::PinOccupied);

    data = MakeData();
    data.m_nodes[0] = Node(1, "Single.Float");
    data.m_connections = {{1, "Value", 2, "A"}, {1, "Value", 2, "B"}};
    check(data, GraphEditResult::PinOccupied);

    data = MakeData();
    data.m_connections = {{1, "Result", 1, "A"}};
    check(data, GraphEditResult::WouldCreateCycle);

    // A cycle with a node after it, which is not in the cycle.
    data = MakeData();
    data.m_nodes.insert(data.m_nodes.end(), {Node(3, "Add.Float")});
    data.m_nextNodeId = 4;
    data.m_connections = {{2, "Result", 3, "A"}, {3, "Result", 2, "A"}, {2, "Result", 1, "A"}};
    const GraphLoadError error = LoadOverGraph(data);
    CHECK(error.m_connectResult == GraphEditResult::WouldCreateCycle);
    CHECK((error.m_node.m_value == 2 || error.m_node.m_value == 3));
    CHECK(error.m_name == "A");
}

TEST_CASE("NodeGraphSerializer: a cycle of flow is loaded")
{
    NodeGraphData data;
    data.m_nodes = {Node(1, "Flow.Print"), Node(2, "Flow.Print")};
    data.m_connections = {{1, "Then", 2, "In"}, {2, "Then", 1, "In"}};
    data.m_nextNodeId = 3;
    CHECK(ResultOf(data) == GraphLoadResult::Success);
}
