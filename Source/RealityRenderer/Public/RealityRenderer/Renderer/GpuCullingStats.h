#pragma once

#include <cstdint>

namespace reality::renderer
{

// What the GPU chose to draw in the main view. It is known some frames later, without waiting: it is the one of an older
// frame than the rest of SceneRendererStats. Zeros until then. Phase 7.
struct GpuCullingStats
{
    std::uint32_t instances = 0; // The sum of the next three.
    std::uint32_t frustumCulledInstances = 0;
    std::uint32_t occludedInstances = 0; // Hidden by others.
    std::uint32_t visibleInstances = 0;

    // Of the visible instances with clusters, those of the chosen detail.
    std::uint32_t clusters = 0; // The sum of the next three.
    std::uint32_t culledClusters = 0; // Out of the view or seen from behind.
    std::uint32_t occludedClusters = 0;
    std::uint32_t visibleClusters = 0;

    std::uint32_t triangles = 0; // Drawn, in each geometry pass.
    std::uint32_t droppedItems = 0; // Not zero: the lists of r.Meshlets.Max* are too small, and something is missing.

    // Of the instances in the view, how many others hide, in [0, 100].
    constexpr float GetOccludedPercent() const noexcept
    {
        const std::uint32_t inView = occludedInstances + visibleInstances;
        return inView != 0 ? 100.0f * static_cast<float>(occludedInstances) / static_cast<float>(inView) : 0.0f;
    }

    bool operator==(const GpuCullingStats&) const = default;
};

} // namespace reality::renderer
