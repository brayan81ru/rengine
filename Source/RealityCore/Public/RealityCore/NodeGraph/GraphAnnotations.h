#pragma once

#include <RealityCore/NodeGraph/GraphComment.h>
#include <RealityCore/NodeGraph/GraphGroup.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reality::core
{

class NodeGraph;

// The groups and comments of a graph. They are beside it, and not in it, because no backend sees them: two graphs that
// only differ in this give the same result.
//
// A value type. Threads: not synchronized.
struct GraphAnnotations
{
    std::vector<GraphGroup> m_groups{}; // By increasing id.
    std::vector<GraphComment> m_comments{}; // By increasing id.

    // The nodes leave the groups in which they were, and those that become empty are removed. Returns the id of the new one;
    // zero, and nothing changes, if there are no nodes. nodes: without repetitions, in any order.
    std::uint32_t AddGroup(std::string name, std::span<const NodeId> nodes);

    const GraphGroup* FindGroupOf(NodeId node) const noexcept; // nullptr if it is in none.

    // After removing nodes: takes out of the groups those that no longer exist, and removes the empty groups.
    void Prune(const NodeGraph& graph);

    // What the comments of the structs state. For the ones read from a file, which may be wrong.
    bool IsValid(const NodeGraph& graph) const;

    friend bool operator==(const GraphAnnotations&, const GraphAnnotations&) = default;
};

} // namespace reality::core
