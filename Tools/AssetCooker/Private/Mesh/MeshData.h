#pragma once

#include <Mesh/LodData.h>
#include <Meshlet/ClusterMesh.h>

#include <vector>

namespace reality::cooker
{

struct MeshData
{
    std::vector<LodData> lods; // LOD 0 first.
    bool hasTexCoords1 = false;
    bool hasColors = false;
    ClusterMesh clusters; // Of LOD 0. Empty if the mesh has no hierarchy.
};

} // namespace reality::cooker
