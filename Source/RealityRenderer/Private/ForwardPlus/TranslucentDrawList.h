#pragma once

#include "ForwardPlus/TranslucentDraw.h"

#include <span>
#include <vector>

namespace reality::renderer
{

class GpuScene;
class MeshTables;
class SceneResources;
struct CullingView;
struct SceneProxy;

// The translucent submeshes in the view, from the farthest to the nearest: the order in which they must be blended. In
// the CPU, because the order is of all of them and not of each command, and because they are few. With the LODs and
// never with clusters.
//
// The order is of whole submeshes: the triangles of one, and two that cross each other, may be blended in the wrong one.
// Those at the same distance go in the order of the scene.
//
// Only the CPU, except for the resources it is given. Ownership: SceneRenderer, which reuses it.
// Threads: the Render Thread.
class TranslucentDrawList
{
public:
    // Replaces everything. scene: the one of the last GpuScene::Update. view: the main one, with the same frustum and
    // choice of LOD as CpuCulling.
    void Build(const SceneProxy& scene, const GpuScene& gpuScene, const MeshTables& meshes,
               const SceneResources& resources, const CullingView& view);

    // Valid until the next Build.
    std::span<const TranslucentDraw> GetDraws() const noexcept { return m_draws; }

private:
    std::vector<TranslucentDraw> m_draws;
};

} // namespace reality::renderer
