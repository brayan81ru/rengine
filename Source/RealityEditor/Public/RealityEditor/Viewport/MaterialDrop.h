#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEditor/Picking/ScenePicker.h>
#include <RealityEditor/Viewport/ViewportRay.h>

#include <cstdint>

namespace reality::editor
{

class IEditedScene;
class PickMeshes;
class SceneEditState;

// A material dropped over the viewport goes to the slot of the mesh that is under the mouse, as in Unity, with
// SceneOperations::SetMaterial: one step of undo, and only that slot.
//
// It has a ScenePicker of its own, because the click of SelectionTool must not cancel it. The answer may take some frames,
// while the triangles of a mesh load; dropping another one meanwhile replaces it. On the empty space, nothing happens.
//
// Ownership: the application, with the tools of the viewport. Everything given must outlive it. Threads: the Game Thread.
class MaterialDrop
{
public:
    // meshes: null, as in the tests, picks by the boxes: always the slot 0.
    MaterialDrop(SceneEditState& state, IEditedScene& scene, PickMeshes* meshes) noexcept;

    MaterialDrop(const MaterialDrop&) = delete;
    MaterialDrop& operator=(const MaterialDrop&) = delete;

    void Drop(core::AssetId material, const ViewportRay& ray); // material: not zero (asserted).

    // What a drop there would change, to show it while dragging. Empty while a mesh loads; no entity: nothing.
    std::optional<PickHit> Find(const ViewportRay& ray);

    // Once per frame, after SceneSession::Update. Opening another scene cancels what was waiting.
    void Update();

    bool IsWaiting() const noexcept { return m_picker.IsWaiting(); }

private:
    SceneEditState& m_state;
    IEditedScene& m_scene;
    ScenePicker m_picker;
    ScenePicker m_hover; // Of Find: it must not cancel the drop.
    core::AssetId m_material{};
    std::uint64_t m_generation = 0; // IEditedScene::GetGeneration when it was dropped.
};

} // namespace reality::editor
