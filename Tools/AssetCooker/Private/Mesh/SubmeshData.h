#pragma once

#include <cstdint>
#include <vector>

namespace reality::cooker
{

// Triangles of a LOD with one material. Indices count from the first vertex of the LOD.
struct SubmeshData
{
    std::uint32_t materialSlot = 0;
    std::vector<std::uint32_t> indices;
};

} // namespace reality::cooker
