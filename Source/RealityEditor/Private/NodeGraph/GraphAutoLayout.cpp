#include <RealityEditor/NodeGraph/GraphAutoLayout.h>

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr float kColumnGap = 72.0f; // Room for the wires.
constexpr float kRowGap = 28.0f;

struct Item
{
    core::NodeId m_node{};
    float m_height = 0.0f;
    float m_wanted = 0.0f; // The center that its consumers ask for.
    std::size_t m_order = 0; // Ties and nodes without wires.
};

} // namespace

void GraphAutoLayout::Apply(core::AnnotatedGraph& content, const GraphGeometry::Metrics& metrics)
{
    core::NodeGraph& graph = content.m_graph;
    const auto nodes = graph.GetNodes();
    const auto connections = graph.GetConnections();
    if (nodes.empty())
    {
        return;
    }
    // The column of each node: the longest way to a node that nobody reads. The graph has no cycles, so it ends.
    std::map<core::NodeId, std::size_t> depths;
    for (const core::GraphNode& node : nodes)
    {
        depths[node.m_id] = 0;
    }
    for (std::size_t pass = 0; pass < nodes.size(); ++pass)
    {
        bool hasChanged = false;
        for (const core::GraphConnection& c : connections)
        {
            if (depths[c.m_fromNode] < depths[c.m_toNode] + 1)
            {
                depths[c.m_fromNode] = depths[c.m_toNode] + 1;
                hasChanged = true;
            }
        }
        if (!hasChanged)
        {
            break;
        }
    }
    std::vector<std::vector<Item>> columns;
    for (const core::GraphNode& node : nodes)
    {
        const std::size_t depth = depths[node.m_id];
        columns.resize(std::max(columns.size(), depth + 1));
        columns[depth].push_back(
            {node.m_id, GraphGeometry::MeasureNode(*node.m_type, metrics).y, 0.0f, columns[depth].size()});
    }
    // The node that stays where it is, so that the view and the comments still fit: the first of the right column.
    const core::NodeId anchor = columns.front().front().m_node;
    const glm::vec2 anchorBefore = graph.FindNode(anchor)->m_position;

    std::map<core::NodeId, glm::vec2> positions;
    std::map<core::NodeId, float> heights;
    for (std::size_t column = 0; column < columns.size(); ++column)
    {
        float bottom = 0.0f;
        for (Item& item : columns[column])
        {
            float sum = 0.0f;
            std::size_t count = 0;
            for (const core::GraphConnection& c : connections)
            {
                const auto target = positions.find(c.m_toNode);
                if (c.m_fromNode == item.m_node && target != positions.end())
                {
                    // Toward the row of the input that it feeds, so that the wires of a node do not cross.
                    sum += target->second.y + metrics.m_titleHeight
                        + metrics.m_pinRowHeight * (static_cast<float>(c.m_input) + 0.5f);
                    ++count;
                }
            }
            item.m_wanted = count != 0 ? sum / static_cast<float>(count) : std::numeric_limits<float>::max();
        }
        std::ranges::stable_sort(columns[column], [](const Item& a, const Item& b) {
            return a.m_wanted != b.m_wanted ? a.m_wanted < b.m_wanted : a.m_order < b.m_order;
        });
        const float x = -static_cast<float>(column) * (metrics.m_nodeWidth + kColumnGap);
        bool isFirst = true;
        for (const Item& item : columns[column])
        {
            float top = item.m_wanted == std::numeric_limits<float>::max() ? (isFirst ? 0.0f : bottom + kRowGap)
                                                                           : item.m_wanted - item.m_height * 0.5f;
            if (!isFirst)
            {
                top = std::max(top, bottom + kRowGap);
            }
            positions[item.m_node] = {x, top};
            bottom = top + item.m_height;
            isFirst = false;
        }
    }
    const glm::vec2 offset = anchorBefore - positions[anchor];
    for (const auto& [node, position] : positions)
    {
        graph.SetPosition(node, position + offset);
    }
}

} // namespace reality::editor
