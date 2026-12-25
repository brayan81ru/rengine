#include <RealityEditor/Inspector/AddComponentMenu.h>

#include "MetadataReader.h"

#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Selection/Selection.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <imgui.h>

#include <algorithm>
#include <map>
#include <vector>

namespace reality::editor
{

std::string AddComponentMenu::Draw(IEditedScene& scene, const Selection& selection, const InspectorRegistry& registry)
{
    struct Item
    {
        const engine::ComponentType* type;
        const char* name;
    };

    if (ImGui::IsWindowAppearing())
    {
        m_search.clear();
    }
    ImGui::SetNextItemWidth(220.0f);
    editorui::SearchField("##ComponentSearch", m_search, "Search components...");

    const engine::SceneContext context = scene.GetContext();
    std::map<std::string_view, std::vector<Item>> categories;
    for (const engine::ComponentType& type : context.components.GetAll())
    {
        if (type.m_name == "NameComponent")
        {
            continue;
        }
        const bool isMissing = std::ranges::any_of(selection.GetEntities(), [&](engine::SceneEntityId id) {
            const engine::Entity entity = context.ids.Find(id);
            return entity != engine::kNullEntity
                && type.m_getConst(context.world.GetRegistry(), entity) == nullptr;
        });
        if (!isMissing)
        {
            continue;
        }
        const core::Metadata& metadata = type.m_type->m_metadata;
        const char* const name = MetadataReader::GetText(metadata, core::PropertyMetadata::kDisplayName);
        const char* const category = MetadataReader::GetText(metadata, core::PropertyMetadata::kCategory);
        categories[category != nullptr ? category : "General"].push_back(
            {&type, name != nullptr ? name : type.m_type->m_name.c_str()});
    }

    std::string chosen;
    for (const auto& [category, items] : categories)
    {
        const auto entry = [&](const Item& item) {
            if (editorui::MenuItem(item.name, registry.GetIcon(item.type->m_name)))
            {
                chosen = item.type->m_name;
                ImGui::CloseCurrentPopup();
            }
        };
        if (!m_search.empty())
        {
            for (const Item& item : items)
            {
                if (editorui::MatchesSearch(item.name, m_search))
                {
                    entry(item);
                }
            }
            continue;
        }
        // The categories are literals of the metadata, so they end in a null.
        if (ImGui::BeginMenu(category.data()))
        {
            std::ranges::for_each(items, entry);
            ImGui::EndMenu();
        }
    }
    if (categories.empty())
    {
        ImGui::TextDisabled("Nothing left to add.");
    }
    return chosen;
}

} // namespace reality::editor
