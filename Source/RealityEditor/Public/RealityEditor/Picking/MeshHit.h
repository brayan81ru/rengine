#pragma once

#include <cstdint>

namespace reality::editor
{

// Where a ray meets the triangles of a mesh. See MeshRaycaster::HitTriangles.
struct MeshHit
{
    double m_distance = 0.0; // Meters in the world, from the origin of the ray.
    std::uint32_t m_materialSlot = 0; // Of the submesh of the triangle.
};

} // namespace reality::editor
