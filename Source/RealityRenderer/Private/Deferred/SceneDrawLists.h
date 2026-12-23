#pragma once

#include "Culling/InstanceDrawLists.h"
#include "Meshlets/ClusterDrawLists.h"

#include <RealityRenderCore/RDG/RdgPassFlags.h>

namespace reality::renderer
{

// Everything that a phase of the culling of a view left to draw. See IndirectMeshPass.
struct SceneDrawLists
{
    InstanceDrawLists instances;
    ClusterDrawLists clusters; // Without lists if the view does not use clusters.

    bool HasInstances() const noexcept
    {
        return instances.commands != rendercore::RdgBufferId::Invalid
            && instances.visibleDraws != rendercore::RdgBufferId::Invalid;
    }
    bool HasClusters() const noexcept { return clusters.arguments != rendercore::RdgBufferId::Invalid; }

    // Each part goes in a pass of its own, see IndirectMeshPass::Draw. The graph may merge the one of the clusters with
    // the other, but not if it uses mesh shaders.
    SceneDrawLists GetInstances() const noexcept { return {instances, {}}; }
    SceneDrawLists GetClusters() const noexcept { return {{}, clusters}; }
    rendercore::RdgPassFlags GetClusterPassFlags() const noexcept
    {
        return clusters.backend == ClusterBackend::MeshShader ? rendercore::RdgPassFlags::NeverMerge
                                                              : rendercore::RdgPassFlags::None;
    }
};

} // namespace reality::renderer
