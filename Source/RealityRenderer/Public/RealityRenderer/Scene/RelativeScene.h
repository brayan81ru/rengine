#pragma once

#include <RealityRenderer/Scene/MeshInstance.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <span>
#include <vector>

namespace reality::renderer
{

struct SceneProxy;

// The scene of a frame in float and relative to its camera: where world space, in double, ends. The conversion is
// the one of core::WorldOrigin, so the error grows with the distance to the camera and not with the one to the
// center of the world: there is no jitter however far it is.
//
// The relative space has the axes of the world, only the origin moves. So directions, such as those of the lights,
// are the same in both.
//
// Ownership: a renderer has one and reuses it, which after the first frames allocates nothing.
// Threads: the Render Thread. Workers may read it in tasks that finish before the next Build.
class RelativeScene
{
public:
    // Replaces everything. false, and there are no instances, if the scene has no camera.
    bool Build(const SceneProxy& scene);

    const RelativeCamera& GetCamera() const noexcept { return m_camera; }

    // One for each SceneProxy::meshes, in the same order. Without culling. Valid until the next Build.
    std::span<const MeshInstance> GetMeshes() const noexcept { return m_meshes; }

private:
    RelativeCamera m_camera;
    std::vector<MeshInstance> m_meshes;
};

} // namespace reality::renderer
