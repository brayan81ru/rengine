#include <RealityEditorUI/Commands/ShortcutText.h>

namespace reality::editorui
{

std::string GetShortcutText(ImGuiKeyChord shortcut)
{
    if (shortcut == ImGuiKey_None)
    {
        return {};
    }
    const bool isMac = ImGui::GetIO().ConfigMacOSXBehaviors;
    std::string text;
    if ((shortcut & ImGuiMod_Ctrl) != 0)
    {
        text += isMac ? "Cmd+" : "Ctrl+";
    }
    if ((shortcut & ImGuiMod_Shift) != 0)
    {
        text += "Shift+";
    }
    if ((shortcut & ImGuiMod_Alt) != 0)
    {
        text += "Alt+";
    }
    if ((shortcut & ImGuiMod_Super) != 0)
    {
        text += isMac ? "Ctrl+" : "Super+";
    }
    text += ImGui::GetKeyName(static_cast<ImGuiKey>(shortcut & ~ImGuiMod_Mask_));
    return text;
}

} // namespace reality::editorui
