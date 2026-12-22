#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>

namespace reality::renderer
{

// The result of the culling of the instances, in the graph of a frame. See InstanceCulling and CpuCulling.
struct InstanceDrawLists
{
    // What is drawn with LODs. nvrhi::DrawIndexedIndirectArguments, in the order of DrawBatches::GetCommands.
    // Invalid: there is nothing to draw.
    rendercore::RdgBufferId commands = rendercore::RdgBufferId::Invalid;
    rendercore::RdgBufferId visibleDraws = rendercore::RdgBufferId::Invalid; // VisibleDraw.

    // The visible instances with clusters, for ClusterCulling: std::uint32_t, slots of GpuScene, with a WorkQueueHeader.
    // Invalid if the view does not use clusters.
    rendercore::RdgBufferId clusterInstances = rendercore::RdgBufferId::Invalid;
    rendercore::RdgBufferId clusterInstancesHeader = rendercore::RdgBufferId::Invalid;

    // Only of CullingPhase::First: what the HZB hides, for the second pass. The same types.
    rendercore::RdgBufferId deferredInstances = rendercore::RdgBufferId::Invalid;
    rendercore::RdgBufferId deferredInstancesHeader = rendercore::RdgBufferId::Invalid;
};

} // namespace reality::renderer
