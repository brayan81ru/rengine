#pragma once

#include <Mesh/MeshData.h>
#include <Mesh/MeshSlot.h>

#include <cstddef>
#include <vector>

namespace reality::cooker
{

class MeshWriter
{
public:
    // Bytes of a .rmesh. The mesh has at least a LOD with a submesh.
    static std::vector<std::byte> Write(const MeshData& mesh, const std::vector<MeshSlot>& slots);
};

} // namespace reality::cooker
