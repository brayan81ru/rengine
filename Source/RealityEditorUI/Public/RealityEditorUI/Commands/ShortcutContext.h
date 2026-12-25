#pragma once

#include <string_view>

namespace reality::editorui
{

// What decides whether a shortcut acts, besides the keys. See CommandRegistry::ProcessShortcuts.
struct ShortcutContext
{
    std::string_view focusedPanel{}; // CommandDesc::panel is compared with it.

    // With any of them, no shortcut acts.
    bool isTyping = false; // ImGuiIO::WantTextInput.
    bool isDialogOpen = false; // Also any popup of Dear ImGui.
    bool isNavigating = false; // The keys move the camera.
};

} // namespace reality::editorui
