#pragma once

#include <imgui.h>

namespace reality::editorui
{

// What goes between the buttons and fields of a toolbar. All take the height of a field and center their text in it, which
// the text of Dear ImGui does not do. An empty text draws nothing.
// Threads: the Game Thread, during a frame of Dear ImGui.
void ToolbarText(const char* text, bool isMuted = false);
void ToolbarBadge(const char* text, const ImVec4& color);

// On the current line, which goes on after it.
void ToolbarSeparator();

} // namespace reality::editorui
