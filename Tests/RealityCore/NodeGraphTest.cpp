#include <RealityCore/NodeGraph/GraphTopology.h>

#include "ScopedAssertRecorder.h"
#include "TestGraphSchema.h"

#include <doctest/doctest.h>

#include <limits>

using namespace reality::core;
using Schema = TestGraphSchema;

TEST_CASE("NodeGraph: a new node has its defaults and the next id")
{
    NodeGraph graph(Schema::Get());
    const NodeId first = Schema::Add(graph, "Add.Float");
    const NodeId second = Schema::Add(graph, "Const.Float");
    CHECK(first.m_value == 1);
    CHECK(second.m_value == 2);
    REQUIRE(graph.FindNode(first) != nullptr);
    CHECK(graph.FindNode(first)->m_inputValues.size() == 2);
    CHECK(std::get<float>(graph.FindNode(second)->m_properties[0]) == 1.0f);

    CHECK(graph.RemoveNode(second) == GraphEditResult::Success);
    CHECK(Schema::Add(graph, "Const.Float").m_value == 3); // Ids are never reused.
}

TEST_CASE("NodeGraph: a node type of another schema is rejected")
{
    const ScopedAssertRecorder recorder;
    NodeGraph graph(Schema::Get());
    NodeType foreign;
    foreign.m_name = "Add.Float";
    CHECK_FALSE(graph.AddNode(foreign));
    CHECK(recorder.GetCount() == 1);
}

TEST_CASE("NodeGraph: every result of the edits")
{
    NodeGraph graph(Schema::Get());
    const NodeId constant = Schema::Add(graph, "Const.Float");
    const NodeId add = Schema::Add(graph, "Add.Float");
    const NodeId scale = Schema::Add(graph, "Scale.Vec3");
    const NodeId missing{99};

    CHECK(graph.SetProperty(constant, 0, 2.0f) == GraphEditResult::Success);
    CHECK(graph.SetProperty(missing, 0, 2.0f) == GraphEditResult::UnknownNode);
    CHECK(graph.SetProperty(constant, 1, 2.0f) == GraphEditResult::UnknownPin);
    CHECK(graph.SetProperty(constant, 0, 2.0) == GraphEditResult::IncompatibleTypes);
    CHECK(graph.SetInputValue(add, 1, 3.0f) == GraphEditResult::Success);
    CHECK(graph.SetInputValue(missing, 0, 3.0f) == GraphEditResult::UnknownNode);
    CHECK(graph.SetInputValue(add, 2, 3.0f) == GraphEditResult::UnknownPin);
    CHECK(graph.SetInputValue(add, 0, true) == GraphEditResult::IncompatibleTypes);
    CHECK(graph.SetPosition(add, {4.0f, 5.0f}) == GraphEditResult::Success);
    CHECK(graph.SetPosition(missing, {}) == GraphEditResult::UnknownNode);
    CHECK(graph.RemoveNode(missing) == GraphEditResult::UnknownNode);

    const GraphConnection connection{add, 0, constant, 0};
    CHECK(graph.CanConnect(connection) == GraphEditResult::Success);
    CHECK(graph.GetConnections().empty()); // CanConnect changes nothing.
    CHECK(graph.Disconnect(connection) == GraphEditResult::NotConnected);
    CHECK(graph.Connect(connection) == GraphEditResult::Success);
    CHECK(graph.Connect(connection) == GraphEditResult::AlreadyConnected);
    CHECK(graph.Connect({add, 0, missing, 0}) == GraphEditResult::UnknownNode);
    CHECK(graph.Connect({missing, 0, constant, 0}) == GraphEditResult::UnknownNode);
    CHECK(graph.Connect({add, 2, constant, 0}) == GraphEditResult::UnknownPin);
    CHECK(graph.Connect({add, 1, constant, 1}) == GraphEditResult::UnknownPin);
    CHECK(graph.Disconnect({add, 2, constant, 0}) == GraphEditResult::UnknownPin);
    CHECK(graph.Disconnect({missing, 0, constant, 0}) == GraphEditResult::UnknownNode);
    CHECK(Schema::Connect(graph, scale, "Result", add, "B") == GraphEditResult::IncompatibleTypes);
    CHECK(Schema::Connect(graph, constant, "Value", add, "B") == GraphEditResult::Success);
    const NodeId other = Schema::Add(graph, "Const.Float");
    CHECK(Schema::Connect(graph, other, "Value", add, "B") == GraphEditResult::PinOccupied);
    CHECK(Schema::Connect(graph, constant, "Value", scale, "Vector") == GraphEditResult::Success); // Converted.
    CHECK(graph.Disconnect(connection) == GraphEditResult::Success);
    CHECK(graph.GetConnections().size() == 2);

    // A Single output.
    const NodeId single = Schema::Add(graph, "Single.Float");
    CHECK(Schema::Connect(graph, single, "Value", add, "A") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, single, "Value", scale, "Scale") == GraphEditResult::PinOccupied);

    CHECK(graph.RemoveNode(constant) == GraphEditResult::Success);
    CHECK(graph.GetConnections().size() == 1);
}

TEST_CASE("NodeGraph: cycles of values are rejected and cycles of flow are not")
{
    NodeGraph graph(Schema::Get());
    const NodeId first = Schema::Add(graph, "Add.Float");
    const NodeId second = Schema::Add(graph, "Add.Float");
    const NodeId third = Schema::Add(graph, "Add.Float");
    CHECK(Schema::Connect(graph, first, "Result", first, "A") == GraphEditResult::WouldCreateCycle);
    CHECK(Schema::Connect(graph, first, "Result", second, "A") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, second, "Result", third, "A") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, third, "Result", first, "B") == GraphEditResult::WouldCreateCycle);
    CHECK(graph.GetConnections().size() == 2);

    const NodeId print = Schema::Add(graph, "Flow.Print");
    const NodeId again = Schema::Add(graph, "Flow.Print");
    CHECK(Schema::Connect(graph, print, "Then", print, "In") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, again, "Then", again, "In") == GraphEditResult::Success);
    CHECK(graph.Disconnect({again, 0, again, 0}) == GraphEditResult::Success);
    CHECK(graph.Disconnect({print, 0, print, 0}) == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, print, "Then", again, "In") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, again, "Then", print, "In") == GraphEditResult::Success);
    CHECK(GraphTopology::Sort(graph).size() == graph.GetNodes().size());
}

TEST_CASE("NodeGraph: incoming and outgoing connections are sorted")
{
    NodeGraph graph(Schema::Get());
    const NodeId sum = Schema::Add(graph, "Sum.Float");
    const NodeId first = Schema::Add(graph, "Const.Float");
    const NodeId second = Schema::Add(graph, "Const.Float");
    CHECK(Schema::Connect(graph, second, "Value", sum, "Values") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, first, "Value", sum, "Values") == GraphEditResult::Success);

    const auto incoming = graph.GetIncoming(sum, 0);
    REQUIRE(incoming.size() == 2);
    CHECK(incoming[0].m_fromNode == first);
    CHECK(incoming[1].m_fromNode == second);
    CHECK(graph.GetIncoming(sum, 1).empty());
    CHECK(graph.GetIncoming(NodeId{50}, 0).empty());
    CHECK(graph.GetOutgoing(first, 0).size() == 1);
    CHECK(graph.GetOutgoing(sum, 0).empty());

    NodeGraph copy = graph;
    CHECK(copy.RemoveNode(first) == GraphEditResult::Success);
    CHECK(graph.GetIncoming(sum, 0).size() == 2);
}

TEST_CASE("GraphTopology: the lowest id goes first among the ready nodes")
{
    NodeGraph graph(Schema::Get());
    const NodeId sink = Schema::Add(graph, "Add.Float");   // 1
    const NodeId loose = Schema::Add(graph, "Const.Float"); // 2
    const NodeId late = Schema::Add(graph, "Const.Float");  // 3
    const NodeId early = Schema::Add(graph, "Add.Float");   // 4
    CHECK(Schema::Connect(graph, early, "Result", sink, "A") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, late, "Value", early, "A") == GraphEditResult::Success);

    CHECK(GraphTopology::Sort(graph) == std::vector<NodeId>{loose, late, early, sink});
    const NodeId roots[] = {early, NodeId{77}, early};
    CHECK(GraphTopology::SortUpstream(graph, roots) == std::vector<NodeId>{late, early});
    CHECK(GraphTopology::SortUpstream(graph, {}).empty());
}

TEST_CASE("GraphTopology: does not go past a flow node that is not a root")
{
    NodeGraph graph(Schema::Get());
    const NodeId source = Schema::Add(graph, "Const.Float");
    const NodeId print = Schema::Add(graph, "Flow.Print");
    const NodeId read = Schema::Add(graph, "Flow.Read");
    const NodeId use = Schema::Add(graph, "Flow.Print");
    CHECK(Schema::Connect(graph, source, "Value", print, "Value") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, read, "Result", use, "Value") == GraphEditResult::Success);
    CHECK(Schema::Connect(graph, print, "Then", read, "In") == GraphEditResult::Success);

    const NodeId useRoot[] = {use};
    CHECK(GraphTopology::SortUpstream(graph, useRoot) == std::vector<NodeId>{read, use});
    const NodeId printRoot[] = {print};
    CHECK(GraphTopology::SortUpstream(graph, printRoot) == std::vector<NodeId>{source, print});
}
