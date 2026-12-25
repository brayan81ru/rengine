#include <RealityCore/NodeGraph/GraphAnnotations.h>

#include <RealityCore/NodeGraph/NodeGraph.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace reality::core
{

std::uint32_t GraphAnnotations::AddGroup(std::string name, std::span<const NodeId> nodes)
{
    if (nodes.empty())
    {
        return 0;
    }
    std::vector<NodeId> added(nodes.begin(), nodes.end());
    std::sort(added.begin(), added.end());
    for (GraphGroup& group : m_groups)
    {
        std::erase_if(group.m_nodes,
                      [&added](NodeId node) { return std::binary_search(added.begin(), added.end(), node); });
    }
    std::erase_if(m_groups, [](const GraphGroup& group) { return group.m_nodes.empty(); });

    GraphGroup group;
    group.m_id = m_groups.empty() ? 1 : m_groups.back().m_id + 1;
    group.m_name = std::move(name);
    group.m_nodes = std::move(added);
    m_groups.push_back(std::move(group));
    return m_groups.back().m_id;
}

const GraphGroup* GraphAnnotations::FindGroupOf(NodeId node) const noexcept
{
    for (const GraphGroup& group : m_groups)
    {
        if (std::binary_search(group.m_nodes.begin(), group.m_nodes.end(), node))
        {
            return &group;
        }
    }
    return nullptr;
}

void GraphAnnotations::Prune(const NodeGraph& graph)
{
    for (GraphGroup& group : m_groups)
    {
        std::erase_if(group.m_nodes, [&graph](NodeId node) { return graph.FindNode(node) == nullptr; });
    }
    std::erase_if(m_groups, [](const GraphGroup& group) { return group.m_nodes.empty(); });
}

bool GraphAnnotations::IsValid(const NodeGraph& graph) const
{
    std::uint32_t previous = 0;
    std::set<std::uint32_t> grouped;
    for (const GraphGroup& group : m_groups)
    {
        if (group.m_id <= previous || group.m_nodes.empty())
        {
            return false;
        }
        previous = group.m_id;
        for (int i = 0; i < 3; ++i)
        {
            if (!(group.m_color[i] >= 0.0f && group.m_color[i] <= 1.0f))
            {
                return false;
            }
        }
        NodeId last{};
        for (const NodeId node : group.m_nodes)
        {
            if (node <= last || graph.FindNode(node) == nullptr || !grouped.insert(node.m_value).second)
            {
                return false;
            }
            last = node;
        }
    }
    previous = 0;
    for (const GraphComment& comment : m_comments)
    {
        if (comment.m_id <= previous || !std::isfinite(comment.m_position.x) || !std::isfinite(comment.m_position.y) ||
            !(comment.m_size.x > 0.0f && std::isfinite(comment.m_size.x)) ||
            !(comment.m_size.y > 0.0f && std::isfinite(comment.m_size.y)))
        {
            return false;
        }
        previous = comment.m_id;
    }
    return true;
}

} // namespace reality::core
