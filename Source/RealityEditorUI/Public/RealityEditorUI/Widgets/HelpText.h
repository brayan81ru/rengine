#pragma once

namespace reality::editorui
{

// Secondary text. UTF-8, not a format of printf. Threads: the Game Thread, during a frame of Dear ImGui.
void MutedText(const char* text);

// A mark that shows text while the mouse is over it.
void HelpMarker(const char* text);

} // namespace reality::editorui
