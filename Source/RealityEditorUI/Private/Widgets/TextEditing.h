#pragma once

#include <imgui.h>

#include <string>

namespace reality::editorui
{

// The text inputs of Dear ImGui over a std::string, which grows as the user types: the text is never cut. They return
// true in the frames in which they write to value.
bool InputString(const char* label, const char* hint, std::string& value, ImGuiInputTextFlags flags = 0);
bool InputStringMultiline(const char* label, std::string& value, ImVec2 size);

// Dear ImGui keeps the text of an input that has lost the focus to write it again in its next frame. Call it once that
// must not happen: the caller may have changed the value since.
void DiscardDeactivatedText(ImGuiID id) noexcept;

} // namespace reality::editorui
