#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/MeshletPipelineId.h>

#include <array>

namespace reality::renderer
{

// The pipelines with which a raster pass draws the materials of a program in SceneDrawLists, by MeshPipelineVariant::ToIndex. All with the same pixel
// shader and state: only what comes before the rasterizer is different. See IndirectMeshPass.
struct MeshPipelineSet
{
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> instances{};

    // Without rhi::DeviceFeature::MeshShader, the second ones are Invalid.
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> clusterIndices{}; // IndexBuffer.
    std::array<rendercore::MeshletPipelineId, MeshPipelineVariant::kCount> clusterMeshes{}; // MeshShader.

    // Where a two-sided surface turns, a front face and a back face have the same depth in some pixels, and the last one
    // drawn stays. The order of the clusters changes from run to run, so that pixel would flicker. In the passes with
    // color, their back faces are drawn before with these, and the ones above only draw the front faces, which always
    // win. Invalid in the other variants and passes. LODs do not need it: the order inside of a mesh is always the same.
    std::array<rendercore::GraphicsPipelineId, MeshPipelineVariant::kCount> clusterBackIndices{};
    std::array<rendercore::MeshletPipelineId, MeshPipelineVariant::kCount> clusterBackMeshes{};

    // The ids are Invalid, and not the first pipeline of the library, which is the zero of the arrays.
    MeshPipelineSet() noexcept
    {
        instances.fill(rendercore::GraphicsPipelineId::Invalid);
        clusterIndices.fill(rendercore::GraphicsPipelineId::Invalid);
        clusterMeshes.fill(rendercore::MeshletPipelineId::Invalid);
        clusterBackIndices.fill(rendercore::GraphicsPipelineId::Invalid);
        clusterBackMeshes.fill(rendercore::MeshletPipelineId::Invalid);
    }
};

} // namespace reality::renderer
