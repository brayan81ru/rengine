#pragma once

#include <cstdint>

namespace reality::renderer
{

// The CVars of the culling in a frame, already limited to their ranges:
// - r.Culling.Frustum: does not draw what is out of the view. Defaults to true. It exists already.
// - r.Culling.Occlusion: does not draw what the HZB hides, see HzbPass. Defaults to true. Ticket 7.3.
// - r.Culling.OnCpu: CpuCulling instead of the compute shaders, with the LODs instead of the clusters and without
//   occlusion. Defaults to false. DevelopmentOnly: to compare.
// - r.Mesh.Lod: LOD of every mesh, 0 is the most detailed, limited to those it has. Its default changes to -1: the one
//   that r.Mesh.MaxErrorPixels gives. With 0 or more, meshes with clusters are drawn with that LOD too.
// - r.Mesh.MaxErrorPixels: error on the screen, in pixels, that a mesh may have, both with LODs and with clusters.
//   Smaller is more detailed. Defaults to 1, limited to [0.1, 100].
struct CullingSettings
{
    bool isFrustumCulling = true;
    bool isOcclusionCulling = true; // false also if isOnCpu.
    bool isOnCpu = false;
    std::int32_t forcedLod = -1; // Negative: by its error.
    float maxErrorPixels = 1.0f;

    static CullingSettings FromCVars();
};

} // namespace reality::renderer
