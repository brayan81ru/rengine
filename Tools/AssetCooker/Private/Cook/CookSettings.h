#pragma once

#include <Cook/ClusterSettings.h>
#include <Cook/FontSettings.h>
#include <Cook/TextureSettings.h>

#include <chrono>
#include <cstdint>

namespace reality::cooker
{

// Options of a run. The command line fills them from the sys.Cooker.* CVars (CookSettingsCVars).
struct CookSettings
{
    std::uint64_t maxSourceBytes = 1024ull * 1024ull * 1024ull; // Of each file that is read.
    std::uint32_t maxTriangles = 10'000'000; // Of one mesh, after instancing its nodes.
    std::uint32_t lodCount = 4; // Including LOD 0. 1 to MeshFormat::kMaxLodCount.
    float lodTriangleRatio = 0.5f; // Target triangles of each LOD relative to the previous one.
    float lodMaxRelativeError = 0.05f; // Of the largest side of the bounds of the mesh.
    float overdrawThreshold = 1.05f; // Vertex cache efficiency that the overdraw pass may lose.
    ClusterSettings clusters;
    TextureSettings texture;
    FontSettings font;
    std::chrono::milliseconds shaderTimeout{120000}; // For each run of dxc or spirv-val.
};

} // namespace reality::cooker
