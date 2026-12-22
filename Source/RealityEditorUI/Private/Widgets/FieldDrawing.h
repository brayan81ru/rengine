#pragma once

#include <imgui.h>

namespace reality::editorui
{

// What a field with mixed values shows: an em dash, in UTF-8.
inline constexpr const char* kMixedText = "\xE2\x80\x94";

// The text of a frame, aligned to the left and centered in its height, clipped to [min, max].
void DrawFieldText(ImDrawList& drawList, ImVec2 min, ImVec2 max, const char* text);

} // namespace reality::editorui
