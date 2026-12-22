#include <RealityCore/NodeGraph/GraphTopology.h>

#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <queue>
#include <unordered_set>
#include <utility>

namespace reality::core
{
namespace
{

// Kahn's algorithm over some nodes of a graph, sorted by id, and the value connections between them.
std::vector<NodeId> SortNodes(const NodeGraph& graph, const std::vector<NodeId>& nodes)
{
    const auto indexOf = [&nodes](NodeId id)
    {
        const auto found = std::lower_bound(nodes.begin(), nodes.end(), id);
        return found != nodes.end() && *found == id ? static_cast<std::size_t>(found - nodes.begin()) : nodes.size();
    };

    std::vector<std::pair<std::size_t, std::size_t>> edges; // From and to, as indices in nodes.
    std::vector<std::size_t> pendingInputs(nodes.size(), 0);
    for (std::size_t to = 0; to < nodes.size(); ++to)
    {
        const NodeType& type = *graph.FindNode(nodes[to])->m_type;
        for (std::uint32_t input = 0; input < type.m_inputs.size(); ++input)
        {
            if (graph.GetSchema().FindPinType(type.m_inputs[input].m_type)->m_kind != PinKind::Value)
            {
                continue;
            }
            for (const GraphConnection& connection : graph.GetIncoming(nodes[to], input))
            {
                const std::size_t from = indexOf(connection.m_fromNode);
                if (from != nodes.size())
                {
                    edges.emplace_back(from, to);
                    ++pendingInputs[to];
                }
            }
        }
    }
    std::sort(edges.begin(), edges.end());

    // The lowest index, and so the lowest id, goes first.
    std::priority_queue<std::size_t, std::vector<std::size_t>, std::greater<>> ready;
    for (std::size_t index = 0; index < nodes.size(); ++index)
    {
        if (pendingInputs[index] == 0)
        {
            ready.push(index);
        }
    }

    std::vector<NodeId> order;
    order.reserve(nodes.size());
    while (!ready.empty())
    {
        const std::size_t from = ready.top();
        ready.pop();
        order.push_back(nodes[from]);
        for (auto edge = std::lower_bound(edges.begin(), edges.end(), std::pair(from, std::size_t{0}));
             edge != edges.end() && edge->first == from; ++edge)
        {
            if (--pendingInputs[edge->second] == 0)
            {
                ready.push(edge->second);
            }
        }
    }
    return order;
}

} // namespace

std::vector<NodeId> GraphTopology::Sort(const NodeGraph& graph)
{
    std::vector<NodeId> nodes;
    nodes.reserve(graph.GetNodes().size());
    for (const GraphNode& node : graph.GetNodes())
    {
        nodes.push_back(node.m_id);
    }
    return SortNodes(graph, nodes);
}

std::vector<NodeId> GraphTopology::SortUpstream(const NodeGraph& graph, std::span<const NodeId> roots)
{
    std::vector<NodeId> nodes;
    std::unordered_set<std::uint32_t> isIncluded;
    const auto include = [&](NodeId id)
    {
        if (isIncluded.insert(id.m_value).second)
        {
            nodes.push_back(id);
        }
    };
    for (const NodeId root : roots)
    {
        if (graph.FindNode(root) != nullptr)
        {
            include(root);
        }
    }

    // The first ones are the roots, and the only flow nodes to go past.
    const std::size_t rootCount = nodes.size();
    for (std::size_t next = 0; next < nodes.size(); ++next)
    {
        const GraphNode& node = *graph.FindNode(nodes[next]);
        if (node.m_type->m_isFlowNode && next >= rootCount)
        {
            continue;
        }
        for (std::uint32_t input = 0; input < node.m_type->m_inputs.size(); ++input)
        {
            if (graph.GetSchema().FindPinType(node.m_type->m_inputs[input].m_type)->m_kind != PinKind::Value)
            {
                continue;
            }
            for (const GraphConnection& connection : graph.GetIncoming(node.m_id, input))
            {
                include(connection.m_fromNode);
            }
        }
    }
    std::sort(nodes.begin(), nodes.end());
    return SortNodes(graph, nodes);
}

} // namespace reality::core
