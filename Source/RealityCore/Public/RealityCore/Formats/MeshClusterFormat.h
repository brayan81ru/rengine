#pragma once

#include <cstdint>
#include <limits>

namespace reality::core
{

// Limits of the hierarchy of clusters (meshlets) of a .rmesh. Readers reject a file beyond them, and the shaders size
// their loops with them: changing one is a new meaning, see "Versionado" in docs/formats/README.md.
//
// Each level of detail is made of clusters. A few neighboring clusters form a group; its triangles are simplified
// together, with the border of the group locked, and split again into the clusters of the next level. So a group is a
// border that two levels share, and any mixture of levels that changes only at groups has no cracks.
//
// Sources: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021; Kapoulkine,
// demo/clusterlod.h of meshoptimizer (MIT), which computes the same structure.
struct MeshClusterFormat
{
    // Every device with mesh shaders accepts them (Vulkan guarantees 256 of both). Besides, a vertex fits in 6 bits: the
    // fallback without mesh shaders writes (visible cluster << 6 | vertex) as an index of 24 bits, the largest that
    // Vulkan guarantees without fullDrawIndexUint32.
    static constexpr std::uint32_t kMaxVertices = 64;
    static constexpr std::uint32_t kMaxTriangles = 124;

    static constexpr std::uint32_t kMaxGroupClusters = 32;
    static constexpr std::uint32_t kMaxNodeChildren = 8;
    static constexpr std::uint32_t kMaxNodeDepth = 8; // Levels of nodes, with the root: passes of the traversal.

    // MeshClusterGroup::m_parentError of a group that nothing coarser replaces. Files have no infinity.
    static constexpr float kRootError = std::numeric_limits<float>::max();
};

} // namespace reality::core
