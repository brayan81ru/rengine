#pragma once

#include <cstdint>

namespace reality::renderer
{

// What ClusterCulling counts of each pipeline, by MeshPipelineVariant::ToIndex: ClusterBucketCount of
// Shaders/Meshlets/ClusterQueue.hlsli, an element of a structured buffer. Once everything is counted, the shader leaves
// there the first place of each pipeline in the lists, and whoever fills them takes the next one that is free.
struct ClusterBucketCount
{
    std::uint32_t clusters = 0;
    std::uint32_t triangles = 0;
};

static_assert(sizeof(ClusterBucketCount) == 8);

} // namespace reality::renderer
