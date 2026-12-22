#pragma once

#include <Import/ImportedModel.h>
#include <Mesh/MeshData.h>

namespace reality::cooker
{

class MeshBuilder
{
public:
    // LOD 0: corners encoded and welded, triangles without area removed. The material slot of each
    // submesh is the index of its part. Vertices are not yet in their final order (LodGenerator).
    static MeshData Build(const ImportedModel& model);
};

} // namespace reality::cooker
