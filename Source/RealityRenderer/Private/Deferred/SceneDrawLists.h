#pragma once

#include "Culling/InstanceDrawLists.h"
#include "Meshlets/ClusterDrawLists.h"

namespace reality::renderer
{

// Everything that a phase of the culling of a view left to draw. See IndirectMeshPass.
struct SceneDrawLists
{
    InstanceDrawLists instances;
    ClusterDrawLists clusters; // Ticket 7.5. Until then, always without lists.
};

} // namespace reality::renderer
