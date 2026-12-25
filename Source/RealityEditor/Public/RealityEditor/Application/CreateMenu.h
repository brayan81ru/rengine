#pragma once

#include <RealityEditor/Scene/EntityTemplate.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reality::editorui
{
class CommandRegistry;
}

namespace reality::editor
{

struct LightPresetItem;

// The submenu of a type of light in the menus that create entities: the light of the template and those of the presets
// (LightPresetList). Their commands are added by SceneEditCommands.
//
// Stateless. Threads: the Game Thread; DrawLight during a frame of Dear ImGui, inside of a menu.
class CreateMenu
{
public:
    CreateMenu() = delete;

    static std::span<const LightPresetItem> GetPresets(EntityTemplate kind) noexcept; // Empty: not a light.
    static std::string GetCommand(EntityTemplate kind, std::size_t preset);
    static std::optional<EntityTemplate> FindLight(std::string_view command) noexcept; // By the one of the template.
    static void DrawLight(editorui::CommandRegistry& commands, EntityTemplate kind); // kind: a light (asserted).
};

} // namespace reality::editor
