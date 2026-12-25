#include <RealityEditor/NodeGraph/GraphSelection.h>

#include <RealityCore/NodeGraph/AnnotatedGraph.h>

#include <algorithm>
#include <utility>

namespace reality::editor
{

bool GraphSelection::Contains(core::NodeId node) const noexcept
{
    return std::ranges::find(m_nodes, node) != m_nodes.end();
}

bool GraphSelection::IsEmpty() const noexcept
{
    return m_nodes.empty() && !m_connection && m_group == 0 && m_comment == 0;
}

void GraphSelection::SetNodes(std::vector<core::NodeId> nodes)
{
    Clear();
    m_nodes = std::move(nodes);
}

void GraphSelection::Toggle(core::NodeId node)
{
    m_connection.reset();
    m_group = 0;
    m_comment = 0;
    if (std::erase(m_nodes, node) == 0)
    {
        m_nodes.push_back(node);
    }
}

void GraphSelection::SetConnection(const core::GraphConnection& connection)
{
    Clear();
    m_connection = connection;
}

void GraphSelection::SetGroup(std::uint32_t group)
{
    Clear();
    m_group = group;
}

void GraphSelection::SetComment(std::uint32_t comment)
{
    Clear();
    m_comment = comment;
}

void GraphSelection::Clear() noexcept
{
    m_nodes.clear();
    m_connection.reset();
    m_group = 0;
    m_comment = 0;
}

void GraphSelection::Prune(const core::AnnotatedGraph& graph)
{
    std::erase_if(m_nodes, [&graph](core::NodeId node) { return graph.m_graph.FindNode(node) == nullptr; });
    if (m_connection)
    {
        const auto all = graph.m_graph.GetConnections();
        if (std::ranges::find(all, *m_connection) == all.end())
        {
            m_connection.reset();
        }
    }
    const auto& annotations = graph.m_annotations;
    if (std::ranges::find(annotations.m_groups, m_group, &core::GraphGroup::m_id) == annotations.m_groups.end())
    {
        m_group = 0;
    }
    if (std::ranges::find(annotations.m_comments, m_comment, &core::GraphComment::m_id) == annotations.m_comments.end())
    {
        m_comment = 0;
    }
}

} // namespace reality::editor
