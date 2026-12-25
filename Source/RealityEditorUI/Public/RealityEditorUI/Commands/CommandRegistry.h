#pragma once

#include <RealityEditorUI/Commands/CommandDesc.h>

#include <deque>
#include <string_view>

namespace reality::editorui
{

struct ShortcutContext;

// Every command of the editor, in one place, so that menus, toolbars and shortcuts cannot disagree.
//
//   commands.Add({.id = "scene.save", .label = "Save Scene", .shortcut = ImGuiMod_Ctrl | ImGuiKey_S, .execute = ...});
//
// Two commands may have the same shortcut if their panels are different: the one of the focused panel wins over the one
// without panel. Two with the same shortcut and panel are a mistake: it is logged, and the second one is left without it.
//
// Ownership: the application. What the functions capture must outlive it.
// Threads: the Game Thread.
class CommandRegistry
{
public:
    CommandRegistry() = default;

    CommandRegistry(const CommandRegistry&) = delete;
    CommandRegistry& operator=(const CommandRegistry&) = delete;

    // id: new (asserted). Not from a command.
    void Add(CommandDesc command);

    // nullptr if there is none. Valid as long as the registry.
    const CommandDesc* Find(std::string_view id) const noexcept;

    // In the order in which they were added.
    const std::deque<CommandDesc>& GetCommands() const noexcept { return m_commands; }

    bool IsEnabled(std::string_view id) const;

    // false, and nothing happens, if it does not exist or is not enabled.
    bool Execute(std::string_view id);

    // false, and nothing changes, if there is no such command or the shortcut is taken in the same panel.
    bool SetShortcut(std::string_view id, ImGuiKeyChord shortcut);

    // The enabled command that shortcut means there, or nullptr. Without Dear ImGui: for tests too.
    const CommandDesc* FindShortcut(ImGuiKeyChord shortcut, const ShortcutContext& context) const;

    // Once per frame of Dear ImGui, after drawing. Executes at most one command. The modifiers must be exactly those of
    // the shortcut.
    void ProcessShortcuts(const ShortcutContext& context);

private:
    CommandDesc* FindMutable(std::string_view id) noexcept;

    std::deque<CommandDesc> m_commands; // Its elements do not move.
};

} // namespace reality::editorui
