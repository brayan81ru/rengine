#pragma once

namespace reality::editor
{

class IEditedScene;
class Selection;

// Shows the selection with the outline of the renderer: the only one that writes engine::SelectedComponent.
//
// Stateless. Threads: the Game Thread, before the extraction of each frame.
class SelectionMarks
{
public:
    SelectionMarks() = delete;

    // Leaves the component in the selected entities and in no other.
    static void Apply(IEditedScene& scene, const Selection& selection);
};

} // namespace reality::editor
