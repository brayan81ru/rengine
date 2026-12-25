#pragma once

#include <RealityEditorUI/Icons/Icon.h>

#include <imgui.h>

#include <functional>
#include <string>

namespace reality::editorui
{

// An action of the editor, whoever asks for it: a menu, a toolbar or a shortcut. See CommandRegistry.
struct CommandDesc
{
    std::string id{}; // Such as "scene.save". Never changed: the user may give it another shortcut.
    std::string label{}; // For menus.
    std::string help{}; // For tooltips. May be empty.
    Icon icon = Icon::None;

    // Such as ImGuiMod_Ctrl | ImGuiKey_S; in macOS, Dear ImGui takes Command as Ctrl. ImGuiKey_None: without shortcut.
    ImGuiKeyChord shortcut = ImGuiKey_None;
    bool isRepeated = false; // While the keys are held.

    // The shortcut only works while this panel has the keyboard (PanelHost::GetFocusedPanel). Empty: anywhere.
    std::string panel{};

    std::function<void()> execute{}; // Not empty (asserted).
    std::function<bool()> isEnabled{}; // Empty: always. Called often: it must be cheap.
    std::function<bool()> isChecked{}; // Empty: it has no check mark.
};

} // namespace reality::editorui
