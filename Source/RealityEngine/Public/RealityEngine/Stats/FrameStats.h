#pragma once

#include <RealityRenderCore/RDG/RdgGroupTiming.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <cstdint>
#include <vector>

namespace reality::engine
{

// What the Render Thread tells of a frame it has rendered. See FrameStatsExchange.
struct FrameStats
{
    renderer::SceneRendererStats scene;
    float renderMilliseconds = 0.0f; // Of the Render Thread, without the wait for the presentation.
    std::vector<rendercore::RdgGroupTiming> gpu; // The last ones known, some frames older. Empty if not measured.
    // Of rendercore::RdgGpuTimer, so that nobody counts a graph twice: the one of this frame, and the one of gpu, 0 if not
    // measured.
    std::uint64_t graphNumber = 0;
    std::uint64_t timedGraphNumber = 0;
};

} // namespace reality::engine
