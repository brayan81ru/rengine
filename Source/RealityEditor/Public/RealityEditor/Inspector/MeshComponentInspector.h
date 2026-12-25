#pragma once

#include <RealityEditor/Inspector/IComponentInspector.h>

namespace reality::editor
{

// The section of engine::MeshComponent: its materials are a row for each slot of the mesh, with the name of the slot, instead
// of an array of ids. The rest, with PropertyTree.
//
// A row shows the material that is used: that of the component or, in a muted color, that of the mesh. Reset goes back to the
// latter. The array of the component grows up to the slot that is written and never has zeros at the end, so an object that
// changes nothing saves nothing. Each change is one step of undo.
//
// The slots are those of IEditedScene::FindMesh (RenderMeshInfo), so until the mesh is loaded it says so. With entities of
// different meshes selected, the materials are not shown.
//
// Ownership: InspectorRegistry. Threads: the Game Thread, during a frame of Dear ImGui.
class MeshComponentInspector final : public IComponentInspector
{
public:
    MeshComponentInspector() = default;

    void Draw(const InspectorContext& context, const PropertyHandle& component) override;
};

} // namespace reality::editor
