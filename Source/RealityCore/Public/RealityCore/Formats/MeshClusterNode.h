#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A node of the tree over all the groups of a mesh, which discards at once those whose level is not needed or that are
// out of the view. See MeshSection::ClusterNodes.
//
// The root is the node 0. Nodes are in breadth-first order: the children of the inner nodes follow one another, from
// the node 1 to the last one; those of the leaves, which are groups, cover the ClusterGroups section in the same way.
struct MeshClusterNode
{
    // Sphere that contains those of its children, in mesh space.
    float m_center[3] = {};
    float m_radius = 0.0f;
    float m_maxParentError = 0.0f; // The largest one of its children. If it is acceptable, nothing below is drawn.

    std::uint32_t m_firstChild = 0; // A node, always after this one, or a group.
    std::uint32_t m_childCount = 0; // 1 to MeshClusterFormat::kMaxNodeChildren.
    std::uint32_t m_isLeaf = 0; // 1: its children are groups. 0: nodes. No other value.
};

static_assert(sizeof(MeshClusterNode) == 32);
static_assert(alignof(MeshClusterNode) == 4);
static_assert(offsetof(MeshClusterNode, m_maxParentError) == 16);
static_assert(offsetof(MeshClusterNode, m_firstChild) == 20);
static_assert(offsetof(MeshClusterNode, m_isLeaf) == 28);
static_assert(std::is_trivially_copyable_v<MeshClusterNode> && std::is_standard_layout_v<MeshClusterNode>);

} // namespace reality::core
