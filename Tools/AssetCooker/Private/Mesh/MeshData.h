#pragma once

#include <Mesh/LodData.h>

#include <vector>

namespace reality::cooker
{

struct MeshData
{
    std::vector<LodData> lods; // LOD 0 first.
    bool hasTexCoords1 = false;
    bool hasColors = false;
};

} // namespace reality::cooker
