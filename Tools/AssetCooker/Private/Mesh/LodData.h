#pragma once

#include <Mesh/MeshVertex.h>
#include <Mesh/SubmeshData.h>

#include <vector>

namespace reality::cooker
{

struct LodData
{
    std::vector<MeshVertex> vertices;
    std::vector<SubmeshData> submeshes; // None empty.
    float error = 0.0f; // Meters, as core::MeshLod::m_error.
};

} // namespace reality::cooker
