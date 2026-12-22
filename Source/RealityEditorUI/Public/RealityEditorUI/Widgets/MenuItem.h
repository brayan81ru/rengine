#pragma once

#include <RealityEditorUI/Icons/Icon.h>

namespace reality::editorui
{

// An entry of a menu, in a menu bar or a ContextMenu. true when chosen. All leave the same space for the icon, so that the
// labels line up. shortcut is only shown: the registry of commands (Ticket E.5) is what listens to it.
// Threads: the Game Thread, during a frame of Dear ImGui.
bool MenuItem(const char* label, Icon icon = Icon::None, const char* shortcut = nullptr, bool isEnabled = true);

// With a check mark while value is true. Changes value when chosen, and returns true then.
bool ToggleMenuItem(const char* label, bool& value, const char* shortcut = nullptr, bool isEnabled = true);

} // namespace reality::editorui
