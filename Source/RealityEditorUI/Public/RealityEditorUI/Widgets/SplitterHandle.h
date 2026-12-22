#pragma once

#include <RealityEditorUI/Widgets/SplitterAxis.h>

#include <imgui.h>

#include <cstdint>

namespace reality::editorui
{

enum class SplitterState : std::uint8_t
{
    Idle = 0, // Only the gutter: nothing is drawn.
    Hovered,
    Active,
};

// The line with its grip of three dots, inside the gutter [min, max]. Shared by Splitter and by the separators of the
// docked panels, so that all the borders look the same. A gutter too small for the grip only has the line.
// Threads: the Game Thread, during a frame of Dear ImGui.
void DrawSplitterHandle(ImDrawList& drawList, SplitterAxis axis, ImVec2 min, ImVec2 max, SplitterState state);

} // namespace reality::editorui
