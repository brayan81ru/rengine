#include <RealityEditor/NodeGraph/GraphGeometry.h>

#include "GraphWireCurve.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <algorithm>
#include <limits>
#include <variant>

namespace reality::editor
{
namespace
{

float SegmentDistanceSquared(const glm::vec2& point, const glm::vec2& a, const glm::vec2& b) noexcept
{
    const glm::vec2 along = b - a;
    const float length = glm::dot(along, along);
    const float t = length <= 0.0001f ? 0.0f : std::clamp(glm::dot(point - a, along) / length, 0.0f, 1.0f);
    const glm::vec2 offset = point - (a + along * t);
    return glm::dot(offset, offset);
}

void Grow(GraphRect& rect, const GraphRect& other) noexcept
{
    rect.m_min = glm::min(rect.m_min, other.m_min);
    rect.m_max = glm::max(rect.m_max, other.m_max);
}

float PinRows(const core::NodeType& type) noexcept
{
    return static_cast<float>(std::max(type.m_inputs.size(), type.m_outputs.size()));
}

} // namespace

std::uint32_t GraphGeometry::GetPropertySpan(const core::NodeType& type, std::uint32_t property) noexcept
{
    const core::GraphValue& value = type.m_properties[property].m_defaultValue;
    if (std::holds_alternative<std::string>(value))
    {
        return 0;
    }
    return std::holds_alternative<core::GraphObject>(value) ? 3 : 1;
}

glm::vec2 GraphGeometry::MeasureNode(const core::NodeType& type, const Metrics& metrics) noexcept
{
    float height = metrics.m_titleHeight + metrics.m_padding * 2.0f + PinRows(type) * metrics.m_pinRowHeight;
    for (std::uint32_t i = 0; i < type.m_properties.size(); ++i)
    {
        height += static_cast<float>(GetPropertySpan(type, i)) * metrics.m_propertyRowHeight;
    }
    return {metrics.m_nodeWidth, height};
}

void GraphGeometry::Build(const core::AnnotatedGraph& graph, const Metrics& metrics)
{
    m_metrics = metrics;
    m_nodes.clear();
    m_types.clear();
    m_wires.clear();
    m_groups.clear();
    m_comments.clear();
    for (const core::GraphNode& node : graph.m_graph.GetNodes())
    {
        const glm::vec2 size = MeasureNode(*node.m_type, metrics);
        m_nodes.push_back({node.m_id, {node.m_position, node.m_position + size}});
        m_types.push_back(node.m_type);
    }
    for (const core::GraphConnection& connection : graph.m_graph.GetConnections())
    {
        m_wires.push_back({connection, GetPin({connection.m_fromNode, connection.m_output, true}),
                           GetPin({connection.m_toNode, connection.m_input, false})});
    }
    const glm::vec2 margin(metrics.m_groupMargin);
    for (const core::GraphGroup& group : graph.m_annotations.m_groups)
    {
        GraphRect rect{glm::vec2(std::numeric_limits<float>::max()), glm::vec2(std::numeric_limits<float>::lowest())};
        for (const core::NodeId node : group.m_nodes)
        {
            if (const GraphRect* const found = FindNode(node))
            {
                Grow(rect, *found);
            }
        }
        if (rect.m_min.x > rect.m_max.x)
        {
            continue;
        }
        rect.m_min -= margin + glm::vec2(0.0f, metrics.m_groupTitleHeight);
        rect.m_max += margin;
        m_groups.push_back(
            {group.m_id, rect, {rect.m_min, {rect.m_max.x, rect.m_min.y + metrics.m_groupTitleHeight}}});
    }
    for (const core::GraphComment& comment : graph.m_annotations.m_comments)
    {
        const GraphRect rect{comment.m_position, comment.m_position + comment.m_size};
        m_comments.push_back({comment.m_id, rect, rect});
    }
}

const GraphRect* GraphGeometry::FindNode(core::NodeId node) const noexcept
{
    const auto found = std::ranges::lower_bound(m_nodes, node, {}, &Node::m_node);
    return found != m_nodes.end() && found->m_node == node ? &found->m_rect : nullptr;
}

glm::vec2 GraphGeometry::GetPin(const GraphPinRef& pin) const noexcept
{
    const GraphRect* const rect = FindNode(pin.m_node);
    REALITY_ASSERT(rect != nullptr);
    if (rect == nullptr)
    {
        return {};
    }
    const float y = rect->m_min.y + m_metrics.m_titleHeight + m_metrics.m_padding
        + (static_cast<float>(pin.m_pin) + 0.5f) * m_metrics.m_pinRowHeight;
    return {pin.m_isOutput ? rect->m_max.x : rect->m_min.x, y};
}

GraphRect GraphGeometry::GetInputRow(core::NodeId node, std::uint32_t input) const noexcept
{
    const GraphRect* const rect = FindNode(node);
    REALITY_ASSERT(rect != nullptr);
    if (rect == nullptr)
    {
        return {};
    }
    const float top = rect->m_min.y + m_metrics.m_titleHeight + m_metrics.m_padding
        + static_cast<float>(input) * m_metrics.m_pinRowHeight;
    return {{rect->m_min.x, top}, {rect->m_max.x, top + m_metrics.m_pinRowHeight}};
}

GraphRect GraphGeometry::GetPropertyRow(core::NodeId node, std::uint32_t property) const noexcept
{
    const auto found = std::ranges::lower_bound(m_nodes, node, {}, &Node::m_node);
    REALITY_ASSERT(found != m_nodes.end() && found->m_node == node);
    if (found == m_nodes.end() || found->m_node != node)
    {
        return {};
    }
    const core::NodeType& type = *m_types[static_cast<std::size_t>(found - m_nodes.begin())];
    float top = found->m_rect.m_min.y + m_metrics.m_titleHeight + m_metrics.m_padding
        + PinRows(type) * m_metrics.m_pinRowHeight;
    for (std::uint32_t i = 0; i < property; ++i)
    {
        top += static_cast<float>(GetPropertySpan(type, i)) * m_metrics.m_propertyRowHeight;
    }
    const float height = static_cast<float>(GetPropertySpan(type, property)) * m_metrics.m_propertyRowHeight;
    return {{found->m_rect.m_min.x, top}, {found->m_rect.m_max.x, top + height}};
}

std::optional<GraphRect> GraphGeometry::GetBounds() const noexcept
{
    std::optional<GraphRect> bounds;
    const auto add = [&bounds](const GraphRect& rect) {
        if (!bounds)
        {
            bounds = rect;
        }
        Grow(*bounds, rect);
    };
    for (const Node& node : m_nodes)
    {
        add(node.m_rect);
    }
    for (const Group& comment : m_comments)
    {
        add(comment.m_rect);
    }
    return bounds;
}

core::NodeId GraphGeometry::HitNode(const glm::vec2& point) const noexcept
{
    for (std::size_t i = m_nodes.size(); i-- > 0;)
    {
        if (m_nodes[i].m_rect.Contains(point))
        {
            return m_nodes[i].m_node;
        }
    }
    return {};
}

std::optional<GraphPinRef> GraphGeometry::HitPin(const glm::vec2& point, float radius) const noexcept
{
    std::optional<GraphPinRef> best;
    float nearest = radius * radius;
    for (std::size_t n = 0; n < m_nodes.size(); ++n)
    {
        const Node& node = m_nodes[n];
        if (point.x < node.m_rect.m_min.x - radius || point.x > node.m_rect.m_max.x + radius
            || point.y < node.m_rect.m_min.y || point.y > node.m_rect.m_max.y + radius)
        {
            continue;
        }
        for (int side = 0; side < 2; ++side)
        {
            const std::size_t count = side == 0 ? m_types[n]->m_inputs.size() : m_types[n]->m_outputs.size();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const GraphPinRef pin{node.m_node, i, side == 1};
                const glm::vec2 offset = point - GetPin(pin);
                const float distance = glm::dot(offset, offset);
                if (distance <= nearest)
                {
                    nearest = distance;
                    best = pin;
                }
            }
        }
    }
    return best;
}

std::optional<core::GraphConnection> GraphGeometry::HitWire(const glm::vec2& point, float radius) const noexcept
{
    constexpr int kSamples = 28;
    for (std::size_t w = m_wires.size(); w-- > 0;)
    {
        const Wire& wire = m_wires[w];
        const float control = GetWireControlOffset(wire.m_from, wire.m_to);
        const glm::vec2 p1 = wire.m_from + glm::vec2(control, 0.0f);
        const glm::vec2 p2 = wire.m_to - glm::vec2(control, 0.0f);
        glm::vec2 previous = wire.m_from;
        for (int i = 1; i <= kSamples; ++i)
        {
            const float t = static_cast<float>(i) / kSamples;
            const float u = 1.0f - t;
            const glm::vec2 current = wire.m_from * (u * u * u) + p1 * (3.0f * u * u * t) + p2 * (3.0f * u * t * t)
                + wire.m_to * (t * t * t);
            if (SegmentDistanceSquared(point, previous, current) <= radius * radius)
            {
                return wire.m_connection;
            }
            previous = current;
        }
    }
    return std::nullopt;
}

std::uint32_t GraphGeometry::HitGroupTitle(const glm::vec2& point) const noexcept
{
    for (const Group& group : m_groups)
    {
        if (group.m_title.Contains(point))
        {
            return group.m_id;
        }
    }
    return 0;
}

std::uint32_t GraphGeometry::HitComment(const glm::vec2& point) const noexcept
{
    for (const Group& comment : m_comments)
    {
        if (comment.m_rect.Contains(point))
        {
            return comment.m_id;
        }
    }
    return 0;
}

} // namespace reality::editor
