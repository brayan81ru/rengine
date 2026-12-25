#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// How the hierarchy of clusters (meshlets) of a mesh is built.
struct ModelClusterSettings
{
    bool m_isEnabled = true;
    std::uint32_t m_minTriangles = 1024; // Of LOD 0. Smaller meshes have none.
    std::uint32_t m_groupSize = 16; // [4, 24]. Clusters that are simplified together, on average.
    float m_simplifyRatio = 0.5f; // [0.01, 0.99]. Target triangles of each level relative to the previous one.
    float m_stuckRatio = 0.85f; // [0.01, 0.99]. A group that keeps more than this is not simplified again.
    float m_coneWeight = 0.25f; // [0, 1]. 0: clusters as round as possible. 1: with normals as similar as possible.

    friend bool operator==(const ModelClusterSettings&, const ModelClusterSettings&) = default;
};

} // namespace reality::assetmeta
