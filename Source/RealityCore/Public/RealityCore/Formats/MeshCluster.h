#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Up to 64 vertices and 124 triangles of one material, of any level of detail. See MeshSection::Clusters.
//
// It is drawn if its own error is acceptable and the one of its group (MeshClusterGroup::m_parentError) is not.
struct MeshCluster
{
    // Sphere around its vertices, in mesh space and meters: for frustum and occlusion.
    float m_boundsCenter[3] = {};
    float m_boundsRadius = 0.0f;

    // Sphere and error with which its level is chosen: exactly the bits of m_center, m_radius and m_parentError of the
    // group that was simplified to make it, so that both always decide the opposite. In level 0, the sphere is the one
    // of the bounds and the error is 0.
    float m_lodCenter[3] = {};
    float m_lodRadius = 0.0f;
    float m_lodError = 0.0f; // Meters. Finite, not negative.

    // Cone of the normals, divided by 127: every triangle is seen from behind if
    //   dot(boundsCenter - camera, axis) >= cutoff * length(boundsCenter - camera) + boundsRadius
    // Cutoff 127: never. Not valid for two-sided materials.
    // Source: meshopt_computeMeshletBounds, and "Real-Time Rendering", 4th edition, 19.3.
    std::int8_t m_coneAxis[3] = {};
    std::int8_t m_coneCutoff = 127;

    std::uint32_t m_firstVertex = 0; // In the ClusterVertices section.
    std::uint32_t m_firstTriangle = 0; // In the ClusterTriangles section.
    std::uint8_t m_vertexCount = 0; // 3 to MeshClusterFormat::kMaxVertices.
    std::uint8_t m_triangleCount = 0; // 1 to MeshClusterFormat::kMaxTriangles.
    std::uint16_t m_level = 0; // 0 is the original geometry. Only for debugging and statistics.
    std::uint32_t m_submesh = 0; // Of LOD 0, which gives the material.
    std::uint32_t m_group = 0; // The one that contains it, in the ClusterGroups section.
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(MeshCluster) == 64);
static_assert(alignof(MeshCluster) == 4);
static_assert(offsetof(MeshCluster, m_lodCenter) == 16);
static_assert(offsetof(MeshCluster, m_lodError) == 32);
static_assert(offsetof(MeshCluster, m_coneAxis) == 36);
static_assert(offsetof(MeshCluster, m_firstVertex) == 40);
static_assert(offsetof(MeshCluster, m_vertexCount) == 48);
static_assert(offsetof(MeshCluster, m_level) == 50);
static_assert(offsetof(MeshCluster, m_submesh) == 52);
static_assert(std::is_trivially_copyable_v<MeshCluster> && std::is_standard_layout_v<MeshCluster>);

} // namespace reality::core
