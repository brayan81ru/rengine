#pragma once

#include <RealityCore/Formats/MeshClusterFormat.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Clusters of the same level and submesh that were simplified together. See MeshSection::ClusterGroups.
struct MeshClusterGroup
{
    // Sphere that contains the m_lodCenter spheres of its clusters, and so also their vertices, in mesh space.
    float m_center[3] = {};
    float m_radius = 0.0f;

    // Error, in meters, of the clusters that replace it: never smaller than MeshCluster::m_lodError of its own ones.
    // MeshClusterFormat::kRootError if nothing does.
    float m_parentError = MeshClusterFormat::kRootError;

    // Range in the Clusters section. The ranges of the groups follow one another and cover it all.
    std::uint32_t m_firstCluster = 0;
    std::uint32_t m_clusterCount = 0; // 1 to MeshClusterFormat::kMaxGroupClusters.
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(MeshClusterGroup) == 32);
static_assert(alignof(MeshClusterGroup) == 4);
static_assert(offsetof(MeshClusterGroup, m_parentError) == 16);
static_assert(offsetof(MeshClusterGroup, m_firstCluster) == 20);
static_assert(std::is_trivially_copyable_v<MeshClusterGroup> && std::is_standard_layout_v<MeshClusterGroup>);

} // namespace reality::core
