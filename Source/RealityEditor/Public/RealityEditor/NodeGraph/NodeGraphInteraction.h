#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphConnection.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityEditor/NodeGraph/GraphPinRef.h>
#include <RealityEditor/NodeGraph/GraphRect.h>

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace reality::editor
{

class GraphGeometry;
class GraphSelection;
class GraphViewTransform;
class INodeGraphDocument;
struct GraphCanvasInput;

// What the mouse does on the canvas: move the view, select, drag nodes, groups and comments, and drag wires. The behavior is
// that of the previous editor of the author (C) Brayan Rivas. Without Dear ImGui, so the tests move the mouse.
//
// - A drag is one step of undo. Escape cancels it.
// - A wire that leaves an input that has a connection takes that connection, and dropping it on the empty canvas removes
//   it. A new one dropped there asks for the menu of nodes that it fits.
//
// Ownership: NodeGraphCanvas. Threads: the Game Thread.
class NodeGraphInteraction
{
public:
    enum class MenuKind : std::uint8_t
    {
        AddNode,
        Node,
        Pin,
        Wire,
        Group,
        Comment,
    };

    // What the canvas must open in this frame.
    struct MenuRequest
    {
        MenuKind m_kind = MenuKind::AddNode;
        glm::vec2 m_position{0.0f}; // Of the canvas.
        std::optional<GraphPinRef> m_pin{}; // Of Pin, and of AddNode when a wire was dropped.
    };

    struct Output
    {
        std::optional<MenuRequest> m_menu{};
        std::string m_status{}; // Why a connection was refused, to show it for a moment. Usually empty.
    };

    // Once per frame. geometry: of the graph as it is now; Build it again if this changes the document.
    Output Update(const GraphCanvasInput& input, INodeGraphDocument& document, const GraphGeometry& geometry,
                  GraphViewTransform& view, GraphSelection& selection);

    void Cancel(INodeGraphDocument& document); // The tab is hidden or closed during a drag.

    // To draw them. Empty if it is not happening.
    std::optional<GraphRect> GetMarquee() const noexcept; // Of the canvas.
    std::optional<GraphPinRef> GetWireStart() const noexcept;
    glm::vec2 GetWireEnd() const noexcept { return m_current; } // Of the canvas: the cursor.
    bool IsBusy() const noexcept { return !std::holds_alternative<std::monostate>(m_drag); }

private:
    struct PanDrag
    {
    };
    struct Marquee
    {
        bool m_isAdditive = false;
    };
    struct Move
    {
        std::vector<core::NodeId> m_nodes{};
        std::uint32_t m_comment = 0;
        bool m_hasMoved = false; // Until then there is no step of undo.
    };
    struct Wire
    {
        GraphPinRef m_start{};
        std::optional<core::GraphConnection> m_taken{}; // The one that was there.
    };

    std::variant<std::monostate, PanDrag, Marquee, Move, Wire> m_drag;
    glm::vec2 m_start{0.0f}; // Of the canvas.
    glm::vec2 m_current{0.0f};
};

} // namespace reality::editor
