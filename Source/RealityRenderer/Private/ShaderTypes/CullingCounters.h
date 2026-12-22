#pragma once

#include <cstdint>

namespace reality::renderer
{

// What the culling of the main view counts in a frame: CullingCounters of Shaders/Culling/Counters.hlsli, the only
// element of a structured buffer, all of it with InterlockedAdd. Each object is counted once: what the first pass
// defers is counted by the second one. See CullingReadback.
struct CullingCounters
{
    std::uint32_t instances = 0; // With the flags of the view. The sum of the next three.
    std::uint32_t frustumCulledInstances = 0;
    std::uint32_t occludedInstances = 0;
    std::uint32_t visibleInstances = 0;

    std::uint32_t clusters = 0; // Of the chosen level, of visible instances. The sum of the next three.
    std::uint32_t culledClusters = 0; // Out of the view or seen from behind.
    std::uint32_t occludedClusters = 0;
    std::uint32_t visibleClusters = 0;

    std::uint32_t triangles = 0; // Of visible instances and clusters.
    std::uint32_t droppedItems = 0; // They did not fit in a list. Not zero: there are holes in the image.
    std::uint32_t reserved0 = 0;
    std::uint32_t reserved1 = 0;

    bool operator==(const CullingCounters&) const = default;
};

static_assert(sizeof(CullingCounters) == 48);

} // namespace reality::renderer
