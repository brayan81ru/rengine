#include <RealityEditorUI/Commands/CommandRegistry.h>

#include "../EditorUiLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityEditorUI/Commands/ShortcutContext.h>

#include <imgui.h>

#include <utility>

namespace reality::editorui
{

void CommandRegistry::Add(CommandDesc command)
{
    REALITY_ASSERT_MSG(Find(command.id) == nullptr, "The command already exists");
    REALITY_ASSERT_MSG(static_cast<bool>(command.execute), "A command needs execute");
    if (command.shortcut != ImGuiKey_None)
    {
        for (const CommandDesc& other : m_commands)
        {
            if (other.shortcut == command.shortcut && other.panel == command.panel)
            {
                REALITY_LOG(LogEditorUi, Error, "'{}' has the shortcut of '{}': it is left without one", command.id,
                            other.id);
                command.shortcut = ImGuiKey_None;
                break;
            }
        }
    }
    m_commands.push_back(std::move(command));
}

const CommandDesc* CommandRegistry::Find(std::string_view id) const noexcept
{
    for (const CommandDesc& command : m_commands)
    {
        if (command.id == id)
        {
            return &command;
        }
    }
    return nullptr;
}

CommandDesc* CommandRegistry::FindMutable(std::string_view id) noexcept
{
    return const_cast<CommandDesc*>(std::as_const(*this).Find(id));
}

bool CommandRegistry::IsEnabled(std::string_view id) const
{
    const CommandDesc* command = Find(id);
    return command != nullptr && (!command->isEnabled || command->isEnabled());
}

bool CommandRegistry::Execute(std::string_view id)
{
    if (!IsEnabled(id))
    {
        return false;
    }
    Find(id)->execute();
    return true;
}

bool CommandRegistry::SetShortcut(std::string_view id, ImGuiKeyChord shortcut)
{
    CommandDesc* command = FindMutable(id);
    if (command == nullptr)
    {
        return false;
    }
    if (shortcut != ImGuiKey_None)
    {
        for (const CommandDesc& other : m_commands)
        {
            if (&other != command && other.shortcut == shortcut && other.panel == command->panel)
            {
                return false;
            }
        }
    }
    command->shortcut = shortcut;
    return true;
}

const CommandDesc* CommandRegistry::FindShortcut(ImGuiKeyChord shortcut, const ShortcutContext& context) const
{
    if (shortcut == ImGuiKey_None || context.isTyping || context.isDialogOpen || context.isNavigating)
    {
        return nullptr;
    }
    const CommandDesc* global = nullptr;
    for (const CommandDesc& command : m_commands)
    {
        if (command.shortcut != shortcut || (command.isEnabled && !command.isEnabled()))
        {
            continue;
        }
        if (command.panel.empty())
        {
            global = &command;
        }
        else if (command.panel == context.focusedPanel)
        {
            return &command;
        }
    }
    return global;
}

void CommandRegistry::ProcessShortcuts(const ShortcutContext& context)
{
    const ImGuiKeyChord modifiers = ImGui::GetIO().KeyMods;
    for (const CommandDesc& command : m_commands)
    {
        const ImGuiKeyChord shortcut = command.shortcut;
        if (shortcut == ImGuiKey_None || (shortcut & ImGuiMod_Mask_) != modifiers
            || !ImGui::IsKeyPressed(static_cast<ImGuiKey>(shortcut & ~ImGuiMod_Mask_), command.isRepeated)
            || FindShortcut(shortcut, context) != &command)
        {
            continue;
        }
        command.execute();
        return;
    }
}

} // namespace reality::editorui
