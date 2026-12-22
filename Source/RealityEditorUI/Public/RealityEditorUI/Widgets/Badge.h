#pragma once

#include <imgui.h>

namespace reality::editorui
{

// A short state in a box of its color. As high as its text; in a toolbar use ToolbarBadge.
// Threads: the Game Thread, during a frame of Dear ImGui.
void Badge(const char* text, const ImVec4& color);

} // namespace reality::editorui
