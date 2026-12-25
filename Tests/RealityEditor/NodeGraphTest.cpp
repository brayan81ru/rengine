#include "TestGraphSchema.h"

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityEditor/NodeGraph/GraphCanvasInput.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/NodeGraph/GraphSelection.h>
#include <RealityEditor/NodeGraph/GraphViewTransform.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphInteraction.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>
#include <RealityEditor/NodeGraph/NodeSearch.h>

#include <doctest/doctest.h>

#include <chrono>
#include <optional>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::editor;

namespace
{

// A document that knows nothing of materials: every step keeps a copy of the graph.
class TestDocument final : public INodeGraphDocument
{
public:
    const core::AnnotatedGraph& GetContent() const noexcept override { return m_content; }

    core::AnnotatedGraph& BeginEdit(std::string) override
    {
        m_before = m_content;
        return m_content;
    }

    void CommitEdit() override
    {
        m_undo.push_back(std::move(*m_before));
        m_before.reset();
    }

    void CancelEdit() override
    {
        m_content = std::move(*m_before);
        m_before.reset();
    }

    bool IsEditing() const noexcept override { return m_before.has_value(); }
    bool IsUnique(const core::NodeType&) const noexcept override { return false; }
    std::string GetSubtitle(core::NodeId) const override { return {}; }

    void Undo()
    {
        m_content = std::move(m_undo.back());
        m_undo.pop_back();
    }

    core::AnnotatedGraph m_content{TestGraphSchema::Get()};
    std::optional<core::AnnotatedGraph> m_before{};
    std::vector<core::AnnotatedGraph> m_undo{};
};

// The canvas without a window: the mouse is given to the interaction as the canvas does.
struct Canvas
{
    Canvas() { view.SetArea({{0.0f, 0.0f}, {1600.0f, 900.0f}}); }

    NodeGraphInteraction::Output Send(const GraphCanvasInput& input)
    {
        geometry.Build(document.m_content, {});
        return interaction.Update(input, document, geometry, view, selection);
    }

    NodeGraphInteraction::Output Drag(const glm::vec2& from, const glm::vec2& to)
    {
        GraphCanvasInput input;
        input.m_isHovered = true;
        input.m_mouse = view.ToScreen(from);
        input.m_isLeftPressed = true;
        input.m_isLeftDown = true;
        static_cast<void>(Send(input));
        input.m_isLeftPressed = false;
        input.m_mouseDelta = view.ToScreen(to) - input.m_mouse;
        input.m_mouse = view.ToScreen(to);
        static_cast<void>(Send(input));
        input.m_mouseDelta = {};
        input.m_isLeftDown = false;
        return Send(input);
    }

    glm::vec2 Pin(core::NodeId node, bool isOutput, std::uint32_t pin = 0)
    {
        geometry.Build(document.m_content, {});
        return geometry.GetPin({node, pin, isOutput});
    }

    core::NodeId Add(const char* type, const glm::vec2& position)
    {
        return NodeGraphOperations::AddNode(document, *TestGraphSchema::Get().FindNodeType(type), position);
    }

    TestDocument document{};
    GraphGeometry geometry{};
    GraphViewTransform view{};
    GraphSelection selection{};
    NodeGraphInteraction interaction{};
};

} // namespace

TEST_CASE("Node canvas: add, move, connect, explain, delete and undo everything with a simulated mouse")
{
    Canvas canvas;
    const core::NodeId constant = canvas.Add("Const.Float", {100.0f, 100.0f});
    const core::NodeId sum = canvas.Add("Add.Float", {500.0f, 100.0f});
    const core::NodeId text = canvas.Add("Text", {100.0f, 400.0f});
    const core::NodeGraph& graph = canvas.document.m_content.m_graph;
    REQUIRE(graph.GetNodes().size() == 3);

    // Moving by the title is one step.
    const std::size_t steps = canvas.document.m_undo.size();
    static_cast<void>(canvas.Drag({150.0f, 110.0f}, {170.0f, 150.0f}));
    CHECK(graph.FindNode(constant)->m_position == glm::vec2(120.0f, 140.0f));
    CHECK(canvas.selection.GetActive() == constant);
    CHECK(canvas.document.m_undo.size() == steps + 1);

    // A wire from the output to the input.
    static_cast<void>(canvas.Drag(canvas.Pin(constant, true), canvas.Pin(sum, false)));
    REQUIRE(graph.GetConnections().size() == 1);

    // A text is not a number: nothing changes and the reason is told.
    const NodeGraphInteraction::Output refused =
        canvas.Drag(canvas.Pin(text, true), canvas.Pin(sum, false, 1));
    CHECK_FALSE(refused.m_status.empty());
    CHECK(graph.GetConnections().size() == 1);
    CHECK_FALSE(NodeGraphOperations::ExplainConnect(canvas.document, {text, 0, true}, {sum, 1, false}).empty());

    // Taking the wire of an input and dropping it on nothing disconnects.
    static_cast<void>(canvas.Drag(canvas.Pin(sum, false), {900.0f, 600.0f}));
    CHECK(graph.GetConnections().empty());

    // Marquee and delete.
    static_cast<void>(canvas.Drag({20.0f, 20.0f}, {900.0f, 700.0f}));
    CHECK(canvas.selection.GetNodes().size() == 3);
    CHECK(NodeGraphOperations::RemoveNodes(canvas.document, canvas.selection.GetNodes()) == 3);
    CHECK(graph.GetNodes().empty());

    while (!canvas.document.m_undo.empty())
    {
        canvas.document.Undo();
    }
    CHECK(canvas.document.m_content.m_graph.GetNodes().empty());
    CHECK(canvas.document.m_content.m_graph.GetConnections().empty());
}

TEST_CASE("Node canvas: search, copy and paste")
{
    Canvas canvas;
    const core::NodeId constant = canvas.Add("Const.Float", {0.0f, 0.0f});
    CHECK_FALSE(NodeSearch::Find(canvas.document, "add").empty());
    CHECK(NodeSearch::Find(canvas.document, "nothing like this").empty());

    const std::vector<core::NodeId> nodes{constant};
    const GraphFragment fragment = NodeGraphOperations::Copy(canvas.document, nodes);
    CHECK(NodeGraphOperations::Paste(canvas.document, fragment, {50.0f, 50.0f}).size() == 1);
    CHECK(canvas.document.m_content.m_graph.GetNodes().size() == 2);
}

TEST_CASE("Node canvas: the geometry and the interaction of 500 nodes")
{
    Canvas canvas;
    core::NodeGraph& graph = canvas.document.m_content.m_graph;
    core::NodeId previous{};
    for (int i = 0; i < 500; ++i)
    {
        const core::NodeId node = TestGraphSchema::Add(graph, "Add.Float");
        static_cast<void>(graph.SetPosition(node, {static_cast<float>(i % 25) * 300.0f,
                                                   static_cast<float>(i / 25) * 140.0f}));
        if (previous)
        {
            static_cast<void>(TestGraphSchema::Connect(graph, previous, "Result", node, "A"));
        }
        previous = node;
    }
    constexpr int kFrames = 100;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kFrames; ++i)
    {
        GraphCanvasInput input;
        input.m_isHovered = true;
        input.m_mouse = {800.0f, 450.0f};
        static_cast<void>(canvas.Send(input));
    }
    const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
    MESSAGE("500 nodes, geometry and interaction of one frame: " << time.count() / kFrames << " ms");
    CHECK(canvas.geometry.GetNodes().size() == 500);
}

TEST_CASE("Node canvas: a wire dropped on the canvas, paste, variants and disconnecting are one step each")
{
    Canvas canvas;
    const core::NodeId constant = canvas.Add("Const.Float", {100.0f, 100.0f});
    const core::NodeGraph& graph = canvas.document.m_content.m_graph;

    // The menu of the dropped wire only has what takes a number, and connects it.
    const NodeGraphInteraction::Output dropped = canvas.Drag(canvas.Pin(constant, true), {700.0f, 500.0f});
    REQUIRE(dropped.m_menu);
    REQUIRE(dropped.m_menu->m_pin);
    const auto offered = NodeSearch::Find(canvas.document, "", dropped.m_menu->m_pin);
    CHECK_FALSE(offered.empty());
    for (const core::NodeType* const type : offered)
    {
        CHECK_FALSE(type->m_inputs.empty());
    }
    std::size_t steps = canvas.document.m_undo.size();
    const core::NodeId sum = NodeGraphOperations::AddNode(
        canvas.document, *TestGraphSchema::Get().FindNodeType("Add.Float"), {700.0f, 500.0f}, dropped.m_menu->m_pin);
    CHECK(graph.GetIncoming(sum, 0).size() == 1);
    CHECK(canvas.document.m_undo.size() == ++steps);

    const std::vector<core::NodeId> both{constant, sum};
    const std::vector<core::NodeId> pasted =
        NodeGraphOperations::Paste(canvas.document, NodeGraphOperations::Copy(canvas.document, both), {0.0f, 700.0f});
    REQUIRE(pasted.size() == 2);
    CHECK(graph.GetConnections().size() == 2);
    CHECK(canvas.document.m_undo.size() == ++steps);

    CHECK(NodeGraphOperations::DisconnectNodes(canvas.document, both) == 1);
    CHECK(graph.GetConnections().size() == 1);
    CHECK(canvas.document.m_undo.size() == ++steps);
    CHECK(NodeGraphOperations::DisconnectNodes(canvas.document, both) == 0);
    CHECK(canvas.document.m_undo.size() == steps);
}
