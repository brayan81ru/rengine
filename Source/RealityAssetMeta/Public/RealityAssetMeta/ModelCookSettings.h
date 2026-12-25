#pragma once

#include <RealityAssetMeta/ModelClusterSettings.h>

#include <cstdint>

namespace reality::assetmeta
{

// How the mesh of a model is cooked. The limit of triangles, sys.Cooker.Mesh.MaxTriangles, is of the run and not here.
struct ModelCookSettings
{
    std::uint32_t m_lodCount = 4; // [1, core::MeshFormat::kMaxLodCount]. LOD 0 included.
    float m_lodTriangleRatio = 0.5f; // [0.01, 0.99]. Target triangles of each LOD relative to the previous one.
    float m_lodMaxRelativeError = 0.05f; // [0, 1]. Of the largest side of the bounds of the mesh.
    float m_overdrawThreshold = 1.05f; // [1, 3]. Vertex cache efficiency that the overdraw pass may lose.
    ModelClusterSettings m_clusters{};

    friend bool operator==(const ModelCookSettings&, const ModelCookSettings&) = default;
};

} // namespace reality::assetmeta
