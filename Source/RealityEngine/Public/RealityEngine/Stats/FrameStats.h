#pragma once

#include <RealityRenderCore/RDG/RdgGroupTiming.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <vector>

namespace reality::engine
{

// What the Render Thread tells of a frame it has rendered. See FrameStatsExchange.
struct FrameStats
{
    renderer::SceneRendererStats scene;
    float renderMilliseconds = 0.0f; // Of the Render Thread, without the wait for the presentation.
    std::vector<rendercore::RdgGroupTiming> gpu; // The last ones known, some frames older. Empty if not measured.
};

} // namespace reality::engine
