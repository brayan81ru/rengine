#include <RealityEditor/Assets/AssetSettingsView.h>

#include "../Inspector/MetadataReader.h"

#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

// As PropertyTree::Draw, without one of the properties of the root.
void DrawWithout(const InspectorContext& context, const PropertyHandle& root, std::string_view hidden)
{
    const PropertyDescription description = root.Describe();
    if (hidden.empty() || !description || description.m_type->m_kind != core::TypeKind::Struct)
    {
        PropertyTree::Draw(context, root);
        return;
    }
    std::vector<const core::PropertyInfo*> properties;
    for (const core::PropertyInfo& info : description.m_type->m_properties)
    {
        if (!info.m_isDeprecated && info.m_name != hidden)
        {
            properties.push_back(&info);
        }
    }
    std::ranges::stable_sort(properties, {}, [](const core::PropertyInfo* info) {
        return MetadataReader::GetNumber(info->m_metadata, core::PropertyMetadata::kOrder, 0.0);
    });
    for (const core::PropertyInfo* const info : properties)
    {
        PropertyTree::DrawProperty(context, root.GetChild(info->m_name));
    }
}

void DrawSettings(const InspectorRegistry& registry, AssetPicker* picker, AssetMetaDocument& document,
                  std::string_view search, std::string_view hidden, std::string& wantedLayer)
{
    AssetMetaPropertySource& source = document.GetSource();
    std::vector<PropertyObject> objects;
    for (const EditedAssetMeta& asset : document.GetAssets())
    {
        objects.push_back(asset.m_object);
    }
    const bool hasImport = static_cast<bool>(source.Describe({"Import", {}}));
    const bool hasCook = static_cast<bool>(source.Describe({"Cook", {}}));
    if (!hasImport && !hasCook)
    {
        ImGui::TextWrapped("This asset has no import or cooking settings: its file is its settings.");
        return;
    }
    InspectorContext context{.registry = registry, .session = document.GetSession(), .filter = search, .assets = picker};
    if (hasImport && hidden != "Import" && ImGui::CollapsingHeader("Import", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::PushID("Import");
        DrawWithout(context, PropertyHandle(source, objects, {"Import", {}}), hidden);
        ImGui::PopID();
    }
    if (!hasCook || !ImGui::CollapsingHeader("Cooking", ImGuiTreeNodeFlags_DefaultOpen)
        || !ImGui::BeginTabBar("##CookLayers", ImGuiTabBarFlags_FittingPolicyScroll
                                                  | ImGuiTabBarFlags_DrawSelectedOverline))
    {
        return;
    }
    context.overrides = &source;
    const auto tab = [&](const std::string& component, const std::string& label, bool isOverriding) {
        // The id does not change with the mark.
        const std::string title = label + (isOverriding ? " *" : "") + "###" + component;
        const bool isWanted = component == wantedLayer;
        if (!ImGui::BeginTabItem(title.c_str(), nullptr, isWanted ? ImGuiTabItemFlags_SetSelected : 0))
        {
            return;
        }
        ImGui::PushID(component.c_str());
        PropertyTree::Draw(context, PropertyHandle(source, objects, {component, {}}));
        ImGui::PopID();
        ImGui::EndTabItem();
    };
    const std::span<const EditedAssetMeta> assets = document.GetAssets();
    const auto any = [&assets](const auto& says) {
        return std::ranges::any_of(assets, [&says](const EditedAssetMeta& asset) { return says(asset.m_meta.m_cook); });
    };
    tab("Cook", "All targets", any([](const assetmeta::CookLayers& cook) { return !cook.m_base.IsEmpty(); }));
    constexpr std::array kPlatforms{std::pair(assetmeta::CookPlatform::Windows, "Windows"),
                                    std::pair(assetmeta::CookPlatform::Linux, "Linux"),
                                    std::pair(assetmeta::CookPlatform::MacOs, "macOS")};
    for (const auto& [platform, label] : kPlatforms)
    {
        tab("Platform/" + std::string(assetmeta::CookPlatforms::GetName(platform)), label,
            any([platform](const assetmeta::CookLayers& cook) { return cook.m_platforms.contains(platform); }));
    }
    for (const assetmeta::CookProfile& profile : document.GetPolicy().m_profiles)
    {
        tab("Profile/" + profile.m_name, profile.m_name, any([&profile](const assetmeta::CookLayers& cook) {
                return cook.m_profiles.contains(profile.m_name);
            }));
    }
    // Selected by the next frame.
    if (!ImGui::IsWindowAppearing())
    {
        wantedLayer.clear();
    }
    ImGui::EndTabBar();
}

} // namespace

void AssetSettingsView::Draw(AssetMetaDocument& document)
{
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##AssetSettingSearch", m_search, "Search settings...");
    ImGui::Separator();
    if (ImGui::BeginChild("##AssetSettings", ImVec2(0.0f, 0.0f),
                          m_isAutoHeight ? ImGuiChildFlags_AutoResizeY : ImGuiChildFlags_None))
    {
        DrawSettings(m_registry, m_picker, document, m_search, m_hidden, m_wantedLayer);
    }
    ImGui::EndChild();
}

} // namespace reality::editor
