#pragma once

#include <imgui.h>

#include <string>

namespace reality::editorui
{

// "Ctrl+Shift+S", or with "Cmd" where Dear ImGui swaps both (ImGuiIO::ConfigMacOSXBehaviors). Empty for ImGuiKey_None.
// Threads: the Game Thread, with a context of Dear ImGui.
std::string GetShortcutText(ImGuiKeyChord shortcut);

} // namespace reality::editorui
