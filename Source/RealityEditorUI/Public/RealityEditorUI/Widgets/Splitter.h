#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>
#include <RealityEditorUI/Widgets/SplitterAxis.h>

#include <cstdint>

namespace reality::editorui
{

// Which side of the splitter has the size that it changes: the other one takes the rest.
enum class SplitterSide : std::uint8_t
{
    Before = 0, // Left or top.
    After, // Right or bottom.
};

// The border between two parts of a panel, at the cursor of the layout, EditorMetrics::splitterSize wide. The caller draws
// both parts, with SameLine if the axis is vertical. The panels themselves are separated by the docking.
//
// size: of the part of that side, in the pixels of the interface. While dragged it follows the mouse inside
// [minimum, maximum]; if they cross, minimum wins. Outside of a drag it is not touched.
// length: of the line; 0 takes what is left of the window.
//
// The result has edits, so that the size is saved at finished and not at every pixel. Escape does not cancel.
// Threads: the Game Thread, during a frame of Dear ImGui.
EditResult Splitter(const char* id, SplitterAxis axis, SplitterSide side, float& size, float minimum, float maximum,
                    float length = 0.0f);

} // namespace reality::editorui
