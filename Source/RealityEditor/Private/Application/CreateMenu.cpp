#include <RealityEditor/Application/CreateMenu.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Scene/EntityTemplates.h>
#include <RealityEditor/Scene/LightPresetList.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Widgets/MenuItem.h>

#include <imgui.h>

namespace reality::editor
{

std::span<const LightPresetItem> CreateMenu::GetPresets(EntityTemplate kind) noexcept
{
    switch (kind)
    {
    case EntityTemplate::DirectionalLight: return LightPresetList::GetDirectional();
    case EntityTemplate::PointLight: return LightPresetList::GetPoint();
    case EntityTemplate::SpotLight: return LightPresetList::GetSpot();
    default: return {};
    }
}

std::string CreateMenu::GetCommand(EntityTemplate kind, std::size_t preset)
{
    return std::string(EntityTemplates::GetCommand(kind)) + "." + std::to_string(preset);
}

std::optional<EntityTemplate> CreateMenu::FindLight(std::string_view command) noexcept
{
    for (const EntityTemplate kind :
         {EntityTemplate::DirectionalLight, EntityTemplate::PointLight, EntityTemplate::SpotLight})
    {
        if (command == EntityTemplates::GetCommand(kind))
        {
            return kind;
        }
    }
    return std::nullopt;
}

void CreateMenu::DrawLight(editorui::CommandRegistry& commands, EntityTemplate kind)
{
    const std::span<const LightPresetItem> presets = GetPresets(kind);
    REALITY_ASSERT(!presets.empty());
    const char* const command = EntityTemplates::GetCommand(kind);
    if (!ImGui::BeginMenu(EntityTemplates::GetName(kind), commands.IsEnabled(command)))
    {
        return;
    }
    if (editorui::MenuItem("Default"))
    {
        commands.Execute(command);
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < presets.size(); ++i)
    {
        if (editorui::MenuItem(presets[i].m_name))
        {
            commands.Execute(GetCommand(kind, i));
        }
    }
    ImGui::EndMenu();
}

} // namespace reality::editor
