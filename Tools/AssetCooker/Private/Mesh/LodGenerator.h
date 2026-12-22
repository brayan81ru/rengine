#pragma once

#include <Cook/CookSettings.h>
#include <Mesh/MeshData.h>

namespace reality::cooker
{

class LodGenerator
{
public:
    // Appends simplified LODs to LOD 0 and reorders the triangles and vertices of all of them for the
    // GPU. Each LOD ends up with its own vertices. A LOD that would not have fewer triangles than the
    // previous one ends the chain.
    // Source: meshoptimizer, https://github.com/zeux/meshoptimizer
    static void Generate(MeshData& mesh, const CookSettings& settings);
};

} // namespace reality::cooker
