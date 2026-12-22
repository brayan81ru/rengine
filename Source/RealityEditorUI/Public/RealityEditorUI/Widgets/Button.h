#pragma once

#include <imgui.h>

#include <cstdint>

namespace reality::editorui
{

enum class ButtonStyle : std::uint8_t
{
    Normal = 0,
    Primary, // The main action of a dialog or panel: one at most.
    Danger, // Destroys something.
};

// true when pressed. label: UTF-8, with the id of Dear ImGui after "##". size: 0 in an axis fits the text.
// Threads: the Game Thread, during a frame of Dear ImGui.
bool Button(const char* label, ButtonStyle style = ButtonStyle::Normal, ImVec2 size = ImVec2(0.0f, 0.0f));

} // namespace reality::editorui
