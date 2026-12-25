#include <RealityEditor/NodeGraph/NodeGraphInteraction.h>

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityEditor/NodeGraph/GraphCanvasInput.h>
#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/NodeGraph/GraphSelection.h>
#include <RealityEditor/NodeGraph/GraphViewTransform.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

// In pixels of the screen: how far from them a pin and a wire are still found, and how far a press must go to be a drag.
constexpr float kPinReach = 10.0f;
constexpr float kWireReach = 6.0f;
constexpr float kDragStart = 3.0f;

std::optional<core::GraphConnection> ConnectionOfInput(const INodeGraphDocument& document, const GraphPinRef& pin)
{
    const auto incoming = document.GetContent().m_graph.GetIncoming(pin.m_node, pin.m_pin);
    return incoming.empty() ? std::nullopt : std::optional<core::GraphConnection>(incoming.back());
}

} // namespace

NodeGraphInteraction::Output NodeGraphInteraction::Update(const GraphCanvasInput& input, INodeGraphDocument& document,
                                                          const GraphGeometry& geometry, GraphViewTransform& view,
                                                          GraphSelection& selection)
{
    Output output;
    if (input.m_isHovered && input.m_wheel != 0.0f)
    {
        view.ZoomAt(input.m_mouse, input.m_wheel);
    }
    const float zoom = view.GetZoom();
    const glm::vec2 point = view.ToCanvas(input.m_mouse);
    const glm::vec2 previous = m_current;
    m_current = point;

    if (IsBusy() && input.m_isEscapePressed)
    {
        Cancel(document);
        return output;
    }
    if (std::holds_alternative<PanDrag>(m_drag))
    {
        view.Pan(input.m_mouseDelta);
        if (!input.m_isLeftDown && !input.m_isMiddleDown)
        {
            m_drag = {};
        }
        return output;
    }
    if (auto* const marquee = std::get_if<Marquee>(&m_drag))
    {
        if (input.m_isLeftDown)
        {
            return output;
        }
        const GraphRect rect{glm::min(m_start, m_current), glm::max(m_start, m_current)};
        std::vector<core::NodeId> nodes;
        if (marquee->m_isAdditive)
        {
            nodes.assign(selection.GetNodes().begin(), selection.GetNodes().end());
        }
        // A click without a drag selects nothing.
        if ((rect.m_max.x - rect.m_min.x) * zoom > kDragStart || (rect.m_max.y - rect.m_min.y) * zoom > kDragStart)
        {
            for (const GraphGeometry::Node& node : geometry.GetNodes())
            {
                if (rect.Intersects(node.m_rect) && std::ranges::find(nodes, node.m_node) == nodes.end())
                {
                    nodes.push_back(node.m_node);
                }
            }
        }
        selection.SetNodes(std::move(nodes));
        m_drag = {};
        return output;
    }
    if (auto* const move = std::get_if<Move>(&m_drag))
    {
        if (!input.m_isLeftDown)
        {
            if (move->m_hasMoved)
            {
                document.CommitEdit();
            }
            m_drag = {};
            return output;
        }
        glm::vec2 delta = point - previous;
        if (!move->m_hasMoved)
        {
            if (glm::length(point - m_start) * zoom <= kDragStart || (move->m_nodes.empty() && move->m_comment == 0))
            {
                return output;
            }
            document.BeginEdit("Move");
            move->m_hasMoved = true;
            delta = point - m_start;
        }
        if (delta == glm::vec2(0.0f) || !document.IsEditing())
        {
            return output;
        }
        // The step is open: the reference of BeginEdit is the graph of the document.
        core::AnnotatedGraph& content = const_cast<core::AnnotatedGraph&>(document.GetContent());
        for (const core::NodeId node : move->m_nodes)
        {
            if (const core::GraphNode* const found = content.m_graph.FindNode(node))
            {
                content.m_graph.SetPosition(node, found->m_position + delta);
            }
        }
        for (core::GraphComment& comment : content.m_annotations.m_comments)
        {
            if (comment.m_id == move->m_comment)
            {
                comment.m_position += delta;
            }
        }
        return output;
    }
    if (auto* const wire = std::get_if<Wire>(&m_drag))
    {
        if (input.m_isLeftDown)
        {
            return output;
        }
        const Wire dropped = *wire;
        m_drag = {};
        const std::optional<GraphPinRef> target = geometry.HitPin(point, kPinReach / zoom);
        if (target && *target != dropped.m_start)
        {
            if (dropped.m_taken && !target->m_isOutput && target->m_node == dropped.m_taken->m_toNode
                && target->m_pin == dropped.m_taken->m_input)
            {
                return output; // Back where it was.
            }
            if (NodeGraphOperations::CanConnect(document, dropped.m_start, *target) != core::GraphEditResult::Success)
            {
                output.m_status = NodeGraphOperations::ExplainConnect(document, dropped.m_start, *target);
                return output;
            }
            static_cast<void>(NodeGraphOperations::Connect(document, dropped.m_start, *target, dropped.m_taken));
            return output;
        }
        if (target)
        {
            return output; // A click on a pin.
        }
        if (dropped.m_taken)
        {
            const GraphPinRef end{dropped.m_taken->m_toNode, dropped.m_taken->m_input, false};
            static_cast<void>(NodeGraphOperations::Disconnect(document, end));
        }
        else if (input.m_isHovered && !geometry.HitNode(point) && glm::length(point - m_start) * zoom > kPinReach * 2.0f)
        {
            output.m_menu = MenuRequest{MenuKind::AddNode, point, dropped.m_start};
        }
        return output;
    }

    if (!input.m_isHovered)
    {
        return output;
    }
    if (input.m_isMiddlePressed || (input.m_isLeftPressed && input.m_isPanKeyDown))
    {
        m_drag = PanDrag{};
        return output;
    }
    const std::optional<GraphPinRef> pin = geometry.HitPin(point, kPinReach / zoom);
    const core::NodeId node = geometry.HitNode(point);
    if (input.m_isLeftDoubleClicked && !pin && !node)
    {
        // On a comment or the title of a group, to write on it.
        if (const std::uint32_t comment = geometry.HitComment(point))
        {
            selection.SetComment(comment);
            output.m_menu = MenuRequest{MenuKind::Comment, point, std::nullopt};
            return output;
        }
        if (const std::uint32_t group = geometry.HitGroupTitle(point))
        {
            selection.SetGroup(group);
            output.m_menu = MenuRequest{MenuKind::Group, point, std::nullopt};
            return output;
        }
        output.m_menu = MenuRequest{MenuKind::AddNode, point, std::nullopt};
        return output;
    }
    if (input.m_isRightPressed)
    {
        MenuRequest menu{MenuKind::AddNode, point, std::nullopt};
        if (pin)
        {
            menu = {MenuKind::Pin, point, pin};
        }
        else if (node)
        {
            if (!selection.Contains(node))
            {
                selection.SetNodes({node});
            }
            menu.m_kind = MenuKind::Node;
        }
        else if (const auto connection = geometry.HitWire(point, kWireReach / zoom))
        {
            selection.SetConnection(*connection);
            menu.m_kind = MenuKind::Wire;
        }
        else if (const std::uint32_t comment = geometry.HitComment(point))
        {
            selection.SetComment(comment);
            menu.m_kind = MenuKind::Comment;
        }
        else if (const std::uint32_t group = geometry.HitGroupTitle(point))
        {
            selection.SetGroup(group);
            menu.m_kind = MenuKind::Group;
        }
        output.m_menu = menu;
        return output;
    }
    if (!input.m_isLeftPressed)
    {
        return output;
    }
    m_start = point;
    if (pin)
    {
        Wire wire{*pin, std::nullopt};
        if (!pin->m_isOutput)
        {
            // The wire that is there goes with the cursor.
            if (const auto taken = ConnectionOfInput(document, *pin))
            {
                wire = {{taken->m_fromNode, taken->m_output, true}, taken};
            }
        }
        m_drag = wire;
        return output;
    }
    if (node)
    {
        if (input.m_isAdditive)
        {
            selection.Toggle(node);
            return output;
        }
        if (!selection.Contains(node))
        {
            selection.SetNodes({node});
        }
        else
        {
            // The one that was pressed is the active one.
            std::vector<core::NodeId> nodes(selection.GetNodes().begin(), selection.GetNodes().end());
            std::erase(nodes, node);
            nodes.push_back(node);
            selection.SetNodes(std::move(nodes));
        }
        m_drag = Move{{selection.GetNodes().begin(), selection.GetNodes().end()}, 0, false};
        return output;
    }
    if (const auto connection = geometry.HitWire(point, kWireReach / zoom))
    {
        selection.SetConnection(*connection);
        return output;
    }
    if (const std::uint32_t comment = geometry.HitComment(point))
    {
        selection.SetComment(comment);
        m_drag = Move{{}, comment, false};
        return output;
    }
    if (const std::uint32_t group = geometry.HitGroupTitle(point))
    {
        selection.SetGroup(group);
        for (const core::GraphGroup& found : document.GetContent().m_annotations.m_groups)
        {
            if (found.m_id == group)
            {
                m_drag = Move{found.m_nodes, 0, false};
            }
        }
        return output;
    }
    if (!input.m_isAdditive)
    {
        selection.Clear();
    }
    m_drag = Marquee{input.m_isAdditive};
    return output;
}

void NodeGraphInteraction::Cancel(INodeGraphDocument& document)
{
    if (const auto* const move = std::get_if<Move>(&m_drag); move != nullptr && move->m_hasMoved && document.IsEditing())
    {
        document.CancelEdit();
    }
    m_drag = {};
}

std::optional<GraphRect> NodeGraphInteraction::GetMarquee() const noexcept
{
    if (!std::holds_alternative<Marquee>(m_drag))
    {
        return std::nullopt;
    }
    return GraphRect{glm::min(m_start, m_current), glm::max(m_start, m_current)};
}

std::optional<GraphPinRef> NodeGraphInteraction::GetWireStart() const noexcept
{
    const auto* const wire = std::get_if<Wire>(&m_drag);
    return wire != nullptr ? std::optional<GraphPinRef>(wire->m_start) : std::nullopt;
}

} // namespace reality::editor
