#include <RealityEditor/Assets/AssetMetaPropertySource.h>

#include "../Properties/PropertyValues.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityAssetMeta/CookSettingsResolver.h>
#include <RealityAssetMeta/CookTarget.h>
#include <RealityAssetMeta/SettingsValidator.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace reality::editor
{
namespace
{

using assetmeta::AssetCookSettings;
using assetmeta::AssetImportSettings;
using assetmeta::AssetMetaTypes;
using assetmeta::CookSettingsLayer;
using assetmeta::CookSettingsPatch;
using assetmeta::CookSettingsResolver;

constexpr std::string_view kImport = "Import";
constexpr std::string_view kCook = "Cook";
constexpr std::string_view kPlatform = "Platform/";
constexpr std::string_view kProfile = "Profile/";

// A layer of the cooking settings that an asset can write.
struct Layer
{
    assetmeta::CookTarget target{};
    CookSettingsLayer last = CookSettingsLayer::Asset;
};

// Empty: not a cooking layer of this project.
std::optional<Layer> FindCookLayer(const assetmeta::CookPolicy& policy, std::string_view component)
{
    if (component == kCook)
    {
        return Layer{};
    }
    if (component.starts_with(kPlatform))
    {
        const auto platform = assetmeta::CookPlatforms::FindByName(component.substr(kPlatform.size()));
        return platform ? std::optional(Layer{{platform, {}}, CookSettingsLayer::AssetPlatform}) : std::nullopt;
    }
    if (component.starts_with(kProfile))
    {
        const auto target = policy.MakeTarget(component.substr(kProfile.size()));
        return target ? std::optional(Layer{*target, CookSettingsLayer::AssetProfile}) : std::nullopt;
    }
    return std::nullopt;
}

// nullptr if the asset says nothing in that layer.
template <class Layers>
auto* FindPatch(Layers& layers, const Layer& layer)
{
    decltype(&layers.m_base) found = nullptr;
    if (layer.last == CookSettingsLayer::Asset)
    {
        found = &layers.m_base;
    }
    else if (layer.last == CookSettingsLayer::AssetPlatform)
    {
        const auto at = layers.m_platforms.find(*layer.target.m_platform);
        found = at != layers.m_platforms.end() ? &at->second : nullptr;
    }
    else
    {
        const auto at = layers.m_profiles.find(layer.target.m_profile);
        found = at != layers.m_profiles.end() ? &at->second : nullptr;
    }
    return found;
}

// A copy of the settings, or of what is at path inside of them.
template <class Settings>
PropertyValue MakeValue(const core::TypeRegistry& types, Settings settings, std::string_view path)
{
    auto owner = std::make_shared<Settings>(std::move(settings));
    const core::TypeInfo* const type = AssetMetaTypes::GetType(types, *owner);
    if (type == nullptr)
    {
        return {};
    }
    const core::PropertyTarget target = PropertyValues::Find(*type, AssetMetaTypes::GetData(*owner), path);
    if (target.m_type == nullptr)
    {
        return {};
    }
    return {target.m_type, std::move(owner), target.m_value};
}

template <class Settings>
PropertyWriteResult AssignAt(const core::TypeRegistry& types, Settings& settings, std::string_view path,
                             const PropertyValue& value, std::uint8_t components)
{
    const core::TypeInfo* const type = AssetMetaTypes::GetType(types, settings);
    const core::PropertyTarget target = type != nullptr
        ? PropertyValues::Find(*type, AssetMetaTypes::GetData(settings), path)
        : core::PropertyTarget{};
    return target.m_type == nullptr ? PropertyWriteResult::NotFound
                                    : PropertyValues::Assign(types, target, value, components);
}

EditedAssetMeta* FindAsset(std::vector<EditedAssetMeta>& assets, PropertyObject object) noexcept
{
    return object.m_id >= 1 && object.m_id <= assets.size() ? &assets[object.m_id - 1] : nullptr;
}

// The sizes that a profile limits (CookSettingsResolver). Empty: another setting.
std::optional<std::uint32_t> ReadSize(AssetCookSettings settings, std::string_view path)
{
    if (const auto* const texture = std::get_if<assetmeta::TextureCookSettings>(&settings);
        texture != nullptr && path == "MaxDimension")
    {
        return texture->m_maxDimension;
    }
    if (const auto* const font = std::get_if<assetmeta::FontCookSettings>(&settings);
        font != nullptr && path == "MaxAtlasDimension")
    {
        return font->m_maxAtlasDimension;
    }
    return std::nullopt;
}

} // namespace

AssetMetaPropertySource::AssetMetaPropertySource(const core::TypeRegistry& types, const assetmeta::CookPolicy& policy,
                                                 const assetmeta::AssetCookSettings& defaults,
                                                 std::vector<EditedAssetMeta>& assets) noexcept
    : m_types(types)
    , m_policy(policy)
    , m_defaults(defaults)
    , m_assets(assets)
{
}

PropertyDescription AssetMetaPropertySource::Describe(const PropertyAddress& address) const
{
    const core::TypeInfo* type = nullptr;
    if (address.m_component != kImport)
    {
        type = AssetMetaTypes::GetType(m_types, m_defaults);
    }
    else if (!m_assets.empty())
    {
        type = AssetMetaTypes::GetType(m_types, m_assets.front().m_meta.m_import);
    }
    return type != nullptr ? PropertyValues::Describe(*type, address.m_path) : PropertyDescription{};
}

PropertyValue AssetMetaPropertySource::Read(PropertyObject object, const PropertyAddress& address) const
{
    const EditedAssetMeta* const asset = FindAsset(m_assets, object);
    if (asset == nullptr)
    {
        return {};
    }
    if (address.m_component == kImport)
    {
        return MakeValue(m_types, asset->m_meta.m_import, address.m_path);
    }
    const std::optional<Layer> layer = FindCookLayer(m_policy, address.m_component);
    if (!layer)
    {
        return {};
    }
    const assetmeta::CookLayers& cook = asset->m_meta.m_cook;
    AssetCookSettings settings = CookSettingsResolver::Resolve(m_types, asset->m_meta.m_importer, m_defaults, m_policy,
                                                               &cook, layer->target, layer->last);
    // What this layer says is shown as it says it, also over a limit: GetLimit tells.
    if (const CookSettingsPatch* const patch = FindPatch(cook, *layer))
    {
        patch->ApplyTo(m_types, settings);
    }
    return MakeValue(m_types, std::move(settings), address.m_path);
}

PropertyValue AssetMetaPropertySource::ReadDefault(const PropertyAddress& address) const
{
    if (address.m_component != kImport)
    {
        return MakeValue(m_types, m_defaults, address.m_path);
    }
    return m_assets.empty()
        ? PropertyValue{}
        : MakeValue(m_types, AssetMetaTypes::MakeImportSettings(m_assets.front().m_meta.m_importer), address.m_path);
}

PropertyWriteResult AssetMetaPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                                   const PropertyValue& value, std::uint8_t components)
{
    EditedAssetMeta* const asset = FindAsset(m_assets, object);
    if (asset == nullptr)
    {
        return PropertyWriteResult::NotFound;
    }
    if (address.m_component == kImport)
    {
        AssetImportSettings settings = asset->m_meta.m_import;
        const PropertyWriteResult result = AssignAt(m_types, settings, address.m_path, value, components);
        if (result != PropertyWriteResult::Success)
        {
            return result;
        }
        if (!assetmeta::SettingsValidator::Validate(settings).empty())
        {
            return PropertyWriteResult::Rejected;
        }
        asset->m_meta.m_import = std::move(settings);
        return result;
    }
    const std::optional<Layer> layer = FindCookLayer(m_policy, address.m_component);
    if (!layer)
    {
        return PropertyWriteResult::NotFound;
    }
    CookSettingsPatch* const patch = FindPatch(asset->m_meta.m_cook, *layer);
    if (patch == nullptr || !patch->Has(address.m_path))
    {
        return PropertyWriteResult::ReadOnly;
    }
    AssetCookSettings values = patch->GetValues();
    const PropertyWriteResult result = AssignAt(m_types, values, address.m_path, value, components);
    if (result != PropertyWriteResult::Success)
    {
        return result;
    }
    CookSettingsPatch updated = *patch;
    if (!updated.Set(m_types, address.m_path, values)
        || !assetmeta::SettingsValidator::Validate(updated.GetValues()).empty())
    {
        return PropertyWriteResult::Rejected;
    }
    *patch = std::move(updated);
    return result;
}

bool AssetMetaPropertySource::IsReadOnly(PropertyObject object, const PropertyAddress& address) const
{
    return CanOverride(object, address) && !IsOverridden(object, address);
}

bool AssetMetaPropertySource::CanOverride(PropertyObject object, const PropertyAddress& address) const
{
    if (address.m_component == kImport || FindAsset(m_assets, object) == nullptr
        || !FindCookLayer(m_policy, address.m_component))
    {
        return false;
    }
    const PropertyDescription description = Describe(address);
    return description && description.m_type->m_kind != core::TypeKind::Struct;
}

bool AssetMetaPropertySource::IsOverridden(PropertyObject object, const PropertyAddress& address) const
{
    const EditedAssetMeta* const asset = FindAsset(m_assets, object);
    const std::optional<Layer> layer = FindCookLayer(m_policy, address.m_component);
    if (asset == nullptr || !layer)
    {
        return false;
    }
    const CookSettingsPatch* const patch = FindPatch(asset->m_meta.m_cook, *layer);
    return patch != nullptr && patch->Has(address.m_path);
}

void AssetMetaPropertySource::SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden)
{
    if (!CanOverride(object, address) || IsOverridden(object, address) == isOverridden)
    {
        return;
    }
    assetmeta::AssetMeta& meta = FindAsset(m_assets, object)->m_meta;
    const Layer layer = *FindCookLayer(m_policy, address.m_component);
    if (isOverridden)
    {
        const AssetCookSettings inherited = CookSettingsResolver::Resolve(
            m_types, meta.m_importer, m_defaults, m_policy, &meta.m_cook, layer.target, layer.last);
        CookSettingsPatch* patch = FindPatch(meta.m_cook, layer);
        if (patch == nullptr)
        {
            const CookSettingsPatch empty(meta.m_importer);
            patch = layer.last == CookSettingsLayer::AssetPlatform
                ? &meta.m_cook.m_platforms.emplace(*layer.target.m_platform, empty).first->second
                : &meta.m_cook.m_profiles.emplace(layer.target.m_profile, empty).first->second;
        }
        static_cast<void>(patch->Set(m_types, address.m_path, inherited));
        return;
    }
    CookSettingsPatch* const patch = FindPatch(meta.m_cook, layer);
    patch->Clear(address.m_path);
    // The maps have no empty patches.
    if (patch->IsEmpty() && layer.last == CookSettingsLayer::AssetPlatform)
    {
        meta.m_cook.m_platforms.erase(*layer.target.m_platform);
    }
    else if (patch->IsEmpty() && layer.last == CookSettingsLayer::AssetProfile)
    {
        meta.m_cook.m_profiles.erase(layer.target.m_profile);
    }
}

std::string AssetMetaPropertySource::GetOrigin(PropertyObject object, const PropertyAddress& address) const
{
    if (!CanOverride(object, address))
    {
        return {};
    }
    if (IsOverridden(object, address))
    {
        return "Overridden here";
    }
    const assetmeta::AssetMeta& meta = FindAsset(m_assets, object)->m_meta;
    const Layer layer = *FindCookLayer(m_policy, address.m_component);
    switch (CookSettingsResolver::FindLayer(meta.m_importer, m_policy, &meta.m_cook, layer.target, address.m_path))
    {
    case CookSettingsLayer::Default: return "From: default";
    case CookSettingsLayer::Project: return "From: project";
    case CookSettingsLayer::ProjectPlatform: return "From: project, platform";
    case CookSettingsLayer::ProjectProfile: return "From: project, profile " + layer.target.m_profile;
    case CookSettingsLayer::Asset: return "From: asset, all targets";
    case CookSettingsLayer::AssetPlatform: return "From: asset, platform";
    case CookSettingsLayer::AssetProfile: return "From: asset, profile";
    }
    return {};
}

std::string AssetMetaPropertySource::GetLimit(PropertyObject object, const PropertyAddress& address) const
{
    const EditedAssetMeta* const asset = FindAsset(m_assets, object);
    const std::optional<Layer> layer = FindCookLayer(m_policy, address.m_component);
    if (asset == nullptr || !layer || layer->last != CookSettingsLayer::AssetProfile)
    {
        return {};
    }
    const assetmeta::AssetMeta& meta = asset->m_meta;
    const auto cooked = ReadSize(CookSettingsResolver::Resolve(m_types, meta.m_importer, m_defaults, m_policy,
                                                               &meta.m_cook, layer->target),
                                 address.m_path);
    if (!cooked)
    {
        return {};
    }
    const bool isOverridden = IsOverridden(object, address);
    // What would be said without the profile.
    const auto said = isOverridden
        ? ReadSize(FindPatch(meta.m_cook, *layer)->GetValues(), address.m_path)
        : ReadSize(CookSettingsResolver::Resolve(m_types, meta.m_importer, m_defaults, m_policy, &meta.m_cook,
                                                 {layer->target.m_platform, {}}, CookSettingsLayer::AssetPlatform),
                   address.m_path);
    if (!said || *said <= *cooked)
    {
        return {};
    }
    const std::string limit = "Profile " + layer->target.m_profile + " limits it to " + std::to_string(*cooked);
    return isOverridden ? limit + ": that is what is cooked" : limit + " (without it, " + std::to_string(*said) + ")";
}

} // namespace reality::editor
