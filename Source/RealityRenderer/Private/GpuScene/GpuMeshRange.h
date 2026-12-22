#pragma once

#include <cstdint>

namespace reality::renderer
{

// Elements of a GeometryPool that belong to a mesh.
struct GpuMeshRange
{
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

} // namespace reality::renderer
