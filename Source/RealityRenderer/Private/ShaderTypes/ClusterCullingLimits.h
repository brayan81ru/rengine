#pragma once

#include <cstdint>

namespace reality::renderer
{

// ClusterCullingLimits of Shaders/Meshlets/ClusterQueue.hlsli, push constants of all the passes of ClusterCulling: the
// elements of each buffer, with which the shaders check their indices. See InstanceCullingLimits.
struct ClusterCullingLimits
{
    static constexpr std::uint32_t kOptionCone = 1u << 0; // MeshletSettings::isConeCulling.
    // The candidates are those that the first phase deferred: only the test against the HZB is left.
    static constexpr std::uint32_t kOptionRetest = 1u << 1;
    static constexpr std::uint32_t kOptionMeshShader = 1u << 2; // ClusterBackend::MeshShader.

    // SceneBindings::GetCapacity of each table.
    std::uint32_t instanceCount = 0;
    std::uint32_t meshCount = 0;
    std::uint32_t nodeCount = 0;
    std::uint32_t groupCount = 0;
    std::uint32_t clusterCount = 0;
    std::uint32_t drawCount = 0;

    std::uint32_t inputCapacity = 0; // Of the list that the pass goes through.
    std::uint32_t nodeCapacity = 0; // Of the list of the next level. 0 in the last one, which has only leaves.
    std::uint32_t candidateCapacity = 0;
    std::uint32_t visibleCapacity = 0;
    std::uint32_t deferredCapacity = 0; // What does not fit there is drawn at once.
    std::uint32_t triangleCapacity = 0;

    std::uint32_t options = 0;
    std::uint32_t bucketCount = 0; // DrawBatchKey::GetBucket is lower.
};

static_assert(sizeof(ClusterCullingLimits) <= 128); // What Vulkan guarantees.

} // namespace reality::renderer
