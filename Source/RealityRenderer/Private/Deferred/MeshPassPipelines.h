#pragma once

#include "Deferred/MeshPipelineSet.h"

#include <nvrhi/nvrhi.h>

#include <vector>

namespace reality::renderer
{

// What a raster pass keeps to draw with IndirectMeshPass.
struct MeshPassPipelines
{
    nvrhi::BindingLayoutHandle instanceLayout; // IndirectMeshPass::CreateLayout.
    nvrhi::BindingLayoutHandle clusterLayout;
    std::vector<MeshPipelineSet> programs; // By MaterialProgramId.
};

} // namespace reality::renderer
