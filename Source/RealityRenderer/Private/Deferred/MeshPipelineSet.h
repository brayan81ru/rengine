#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/MeshletPipelineId.h>

#include <array>

namespace reality::renderer
{

// The pipelines with which a raster pass draws SceneDrawLists, by MeshPipelineVariant::ToIndex. All with the same pixel
// shader and state: only what comes before the rasterizer is different. See IndirectMeshPass.
struct MeshPipelineSet
{
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> instances{};

    // Ticket 7.5. Until then, and without rhi::DeviceFeature::MeshShader the second ones, Invalid.
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> clusterIndices{}; // IndexBuffer.
    std::array<rendercore::MeshletPipelineId, MeshPipelineVariant::kCount> clusterMeshes{}; // MeshShader.

    // The ids are Invalid, and not the first pipeline of the library, which is the zero of the arrays.
    MeshPipelineSet() noexcept
    {
        instances.fill(rendercore::GraphicsPipelineId::Invalid);
        clusterIndices.fill(rendercore::GraphicsPipelineId::Invalid);
        clusterMeshes.fill(rendercore::MeshletPipelineId::Invalid);
    }
};

} // namespace reality::renderer
