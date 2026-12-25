#pragma once

#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/NodeGraph/GraphPinRef.h>
#include <RealityEditor/NodeGraph/GraphRect.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reality::core
{
struct AnnotatedGraph;
struct NodeType;
} // namespace reality::core

namespace reality::editor
{

// Where everything of a graph is, in the units of the canvas, and what is under a point. The drawing, the cursor, the
// minimap and the automatic layout use the same numbers. It does not use Dear ImGui, so it is tested without a window.
//
// A node has a title, a row for each pair of an input and an output, and a row for each property that is shown on it: a
// text is not, because it is in the subtitle of the title; a curve or a gradient takes three.
//
// Ownership: NodeGraphCanvas. Threads: the Game Thread.
class GraphGeometry
{
public:
    // editorui::EditorMetrics without the scale of the theme. The values of the previous editor.
    struct Metrics
    {
        float m_nodeWidth = 228.0f;
        float m_titleHeight = 28.0f;
        float m_padding = 10.0f;
        float m_pinRowHeight = 22.0f;
        float m_propertyRowHeight = 26.0f;
        float m_pinRadius = 5.0f;
        float m_groupMargin = 26.0f;
        float m_groupTitleHeight = 24.0f;
    };

    struct Node
    {
        core::NodeId m_node{};
        GraphRect m_rect{};
    };

    struct Wire // A Bezier curve between two points, with horizontal ends.
    {
        core::GraphConnection m_connection{};
        glm::vec2 m_from{0.0f};
        glm::vec2 m_to{0.0f};
    };

    struct Group
    {
        std::uint32_t m_id = 0;
        GraphRect m_rect{};
        GraphRect m_title{}; // What selects and moves it.
    };

    // The rows that a property takes on a node: 0 if it is not shown.
    static std::uint32_t GetPropertySpan(const core::NodeType& type, std::uint32_t property) noexcept;

    static glm::vec2 MeasureNode(const core::NodeType& type, const Metrics& metrics) noexcept;

    // Linear in the size of the graph. Once per frame, and again after a change.
    void Build(const core::AnnotatedGraph& graph, const Metrics& metrics);

    const std::vector<Node>& GetNodes() const noexcept { return m_nodes; } // By increasing id: the last one is on top.
    const std::vector<Wire>& GetWires() const noexcept { return m_wires; }
    const std::vector<Group>& GetGroups() const noexcept { return m_groups; }
    const std::vector<Group>& GetComments() const noexcept { return m_comments; }
    const GraphRect* FindNode(core::NodeId node) const noexcept; // Null: there is none.
    glm::vec2 GetPin(const GraphPinRef& pin) const noexcept; // Its center. It must exist (asserted).
    GraphRect GetPropertyRow(core::NodeId node, std::uint32_t property) const noexcept; // Same. Empty if not shown.
    GraphRect GetInputRow(core::NodeId node, std::uint32_t input) const noexcept; // Same.
    std::optional<GraphRect> GetBounds() const noexcept; // Of the nodes and comments. Empty: there is nothing.

    // The one on top. radius: how far a pin or a wire is still found, in units of the canvas.
    core::NodeId HitNode(const glm::vec2& point) const noexcept;
    std::optional<GraphPinRef> HitPin(const glm::vec2& point, float radius) const noexcept; // The nearest one.
    std::optional<core::GraphConnection> HitWire(const glm::vec2& point, float radius) const noexcept;
    std::uint32_t HitGroupTitle(const glm::vec2& point) const noexcept; // Zero: none.
    std::uint32_t HitComment(const glm::vec2& point) const noexcept; // Zero: none.

private:
    Metrics m_metrics{};
    std::vector<Node> m_nodes;
    std::vector<const core::NodeType*> m_types; // Of m_nodes. Of the schema, so they do not move.
    std::vector<Wire> m_wires;
    std::vector<Group> m_groups;
    std::vector<Group> m_comments;
};

} // namespace reality::editor
