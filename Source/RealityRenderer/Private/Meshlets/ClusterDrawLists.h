#pragma once

#include "Meshlets/ClusterBackend.h"

#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <cstdint>

namespace reality::renderer
{

// The result of ClusterCulling, in the graph of a frame. The buckets are the pipelines, by MeshPipelineVariant::ToIndex.
struct ClusterDrawLists
{
    // A dispatch is limited to 65535 groups in each axis: those of MeshShader have up to kGroupsX columns, and as many
    // rows as needed. The groups beyond the count of the bucket draw nothing.
    static constexpr std::uint32_t kGroupsX = 32768;

    ClusterBackend backend = ClusterBackend::IndexBuffer;

    // One for each bucket: nvrhi::DispatchIndirectArguments with MeshShader, and nvrhi::DrawIndexedIndirectArguments
    // with IndexBuffer. Invalid: there is nothing to draw.
    rendercore::RdgBufferId arguments = rendercore::RdgBufferId::Invalid;

    rendercore::RdgBufferId clusters = rendercore::RdgBufferId::Invalid; // ClusterWorkItem, ordered by bucket.
    rendercore::RdgBufferId buckets = rendercore::RdgBufferId::Invalid; // uint2 for each one: the first cluster and how many.
    rendercore::RdgBufferId indices = rendercore::RdgBufferId::Invalid; // R32_UINT. Only with IndexBuffer.

    // Only of CullingPhase::First: what the HZB hides, for the second pass. ClusterWorkItem, with a WorkQueueHeader.
    rendercore::RdgBufferId deferredClusters = rendercore::RdgBufferId::Invalid;
    rendercore::RdgBufferId deferredClustersHeader = rendercore::RdgBufferId::Invalid;
};

} // namespace reality::renderer
