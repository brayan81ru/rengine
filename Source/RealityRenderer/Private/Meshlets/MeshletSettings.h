#pragma once

#include "Meshlets/ClusterBackend.h"

#include <cstdint>

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::renderer
{

// The CVars of the clusters in a frame, already limited to their ranges. The error on the screen is
// r.Mesh.MaxErrorPixels, see CullingSettings.
// - r.Meshlets.Enabled: draws the meshes that have clusters with them, and not with their LODs. Defaults to true.
// - r.Meshlets.MeshShaders: uses mesh shaders if the device has them. Defaults to true. The image does not change.
// - r.Meshlets.ConeCulling: does not draw the clusters seen from behind, of one-sided materials. Defaults to true.
// - r.Meshlets.MaxNodes: nodes of the hierarchies in each step of the traversal. Defaults to 131072.
// - r.Meshlets.MaxCandidates: clusters to test in each pass. Defaults to 524288.
// - r.Meshlets.MaxVisible: clusters to draw in each pass. Defaults to 131072, at most kMaxVisible.
// - r.Meshlets.MaxTriangles: triangles to draw in each pass, only with ClusterBackend::IndexBuffer: 12 bytes each one.
//   Defaults to 4194304.
//
// The lists have a fixed size, because the GPU cannot ask for memory. What does not fit is not drawn, see
// CullingReadback.
struct MeshletSettings
{
    // 18 bits for the place in the list and 6 for the vertex: see core::MeshClusterFormat::kMaxVertices.
    static constexpr std::uint32_t kMaxVisible = 1u << 18;

    bool isEnabled = true;
    ClusterBackend backend = ClusterBackend::IndexBuffer;
    bool isConeCulling = true;
    std::uint32_t maxNodes = 131072;
    std::uint32_t maxCandidates = 524288;
    std::uint32_t maxVisible = 131072;
    std::uint32_t maxTriangles = 4194304;

    static MeshletSettings FromCVars(const rhi::DeviceCaps& caps);
};

} // namespace reality::renderer
