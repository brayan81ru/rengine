#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

#include <imgui.h>

#include <optional>

namespace reality::editor
{

class IEditedScene;
class Selection;

// Shows the selection with the outline of the renderer: the only one that writes engine::SelectedComponent.
//
// With several entities, each one has the color of EditorPalette of its place in the selection.
//
// Stateless. Threads: the Game Thread, before the extraction of each frame.
class SelectionMarks
{
public:
    SelectionMarks() = delete;

    // Of a selected entity among several: selectionFirst, selectionLast or selectionOther. Nothing if it is alone.
    static std::optional<ImVec4> GetColor(const Selection& selection, engine::SceneEntityId entity) noexcept;

    // Leaves the component in the selected entities and in no other.
    static void Apply(IEditedScene& scene, const Selection& selection);
};

} // namespace reality::editor
