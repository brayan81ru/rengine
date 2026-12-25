#pragma once

#include <RealityEditor/Picking/PickHit.h>
#include <RealityEditor/Viewport/ViewportRay.h>

#include <optional>

namespace reality::editor
{

class IEditedScene;
class PickMeshes;

// Which mesh of the scene is under the mouse, in the CPU: first the boxes, then the triangles from the nearest box on.
//
//   picker.Request(projection.GetRay(mouse));
//   ... if (const std::optional<PickHit> hit = picker.Poll()) { ... }     // In this frame, or a few later.
//
// Hidden meshes are not picked. A mesh whose triangles cannot be loaded counts as its box.
//
// Ownership: SelectionTool. Everything given must outlive it. Threads: the Game Thread. It never waits for a load.
class ScenePicker
{
public:
    // meshes: null, as in the tests, picks by the boxes.
    ScenePicker(IEditedScene& scene, PickMeshes* meshes) noexcept
        : m_scene(scene)
        , m_meshes(meshes)
    {
    }

    // Replaces the one that was waiting.
    void Request(const ViewportRay& ray) { m_ray = ray; }
    void Cancel() noexcept { m_ray.reset(); }
    bool IsWaiting() const noexcept { return m_ray.has_value(); }

    // The result, once, with the scene as it is now. Empty if there is no request or some mesh that decides it is loading.
    std::optional<PickHit> Poll();

private:
    IEditedScene& m_scene;
    PickMeshes* m_meshes;
    std::optional<ViewportRay> m_ray;
};

} // namespace reality::editor
