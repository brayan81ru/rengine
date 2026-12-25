#include <RealityEditor/Deploy/CookPolicyPropertySource.h>

#include "../Properties/PropertyValues.h"

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityAssetMeta/CookSettingsResolver.h>
#include <RealityAssetMeta/CookTarget.h>
#include <RealityAssetMeta/SettingsValidator.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

using assetmeta::AssetCookSettings;
using assetmeta::AssetImporterKind;
using assetmeta::AssetMetaTypes;
using assetmeta::CookSettingsLayer;
using assetmeta::CookSettingsPatch;
using assetmeta::CookSettingsResolver;

constexpr std::string_view kProfileObject = "Profile/";
constexpr std::string_view kCook = "Cook";
constexpr std::string_view kPlatform = "Platform/";
constexpr std::string_view kProfile = "Profile/";

// The settings of an importer in one layer of the project.
struct Layer
{
    AssetImporterKind kind = AssetImporterKind::Texture;
    assetmeta::CookTarget target{};
    CookSettingsLayer last = CookSettingsLayer::Project;
};

std::optional<Layer> FindCookLayer(const assetmeta::CookPolicy& policy, std::string_view component)
{
    const std::size_t slash = component.find('/');
    if (slash == std::string_view::npos)
    {
        return std::nullopt;
    }
    const auto kind = assetmeta::AssetImporterKinds::FindByName(component.substr(0, slash));
    if (!kind || std::holds_alternative<std::monostate>(AssetMetaTypes::MakeCookSettings(*kind)))
    {
        return std::nullopt;
    }
    const std::string_view rest = component.substr(slash + 1);
    if (rest == kCook)
    {
        return Layer{*kind, {}, CookSettingsLayer::Project};
    }
    if (rest.starts_with(kPlatform))
    {
        const auto platform = assetmeta::CookPlatforms::FindByName(rest.substr(kPlatform.size()));
        return platform ? std::optional(Layer{*kind, {platform, {}}, CookSettingsLayer::ProjectPlatform})
                        : std::nullopt;
    }
    if (rest.starts_with(kProfile))
    {
        const auto target = policy.MakeTarget(rest.substr(kProfile.size()));
        return target ? std::optional(Layer{*kind, *target, CookSettingsLayer::ProjectProfile}) : std::nullopt;
    }
    return std::nullopt;
}

// nullptr if the component is not the object of a profile.
auto* FindProfile(auto& policy, std::string_view component)
{
    decltype(&policy.m_profiles.front()) found = nullptr;
    if (component.starts_with(kProfileObject))
    {
        const std::string_view name = component.substr(kProfileObject.size());
        for (auto& profile : policy.m_profiles)
        {
            if (profile.m_name == name)
            {
                found = &profile;
            }
        }
    }
    return found;
}

// nullptr if the project says nothing in that layer.
auto* FindPatch(auto& policy, const Layer& layer)
{
    decltype(&policy.m_layers.begin()->second.m_base) found = nullptr;
    const auto layers = policy.m_layers.find(layer.kind);
    if (layers == policy.m_layers.end())
    {
        return found;
    }
    if (layer.last == CookSettingsLayer::Project)
    {
        found = &layers->second.m_base;
    }
    else if (layer.last == CookSettingsLayer::ProjectPlatform)
    {
        const auto at = layers->second.m_platforms.find(*layer.target.m_platform);
        found = at != layers->second.m_platforms.end() ? &at->second : nullptr;
    }
    else
    {
        const auto at = layers->second.m_profiles.find(layer.target.m_profile);
        found = at != layers->second.m_profiles.end() ? &at->second : nullptr;
    }
    return found;
}

// A copy of the settings, or of what is at path inside of them.
PropertyValue MakeSettingsValue(const core::TypeRegistry& types, AssetCookSettings settings, std::string_view path)
{
    auto owner = std::make_shared<AssetCookSettings>(std::move(settings));
    const core::TypeInfo* const type = AssetMetaTypes::GetType(types, *owner);
    if (type == nullptr)
    {
        return {};
    }
    const core::PropertyTarget target = PropertyValues::Find(*type, AssetMetaTypes::GetData(*owner), path);
    return target.m_type == nullptr ? PropertyValue{}
                                    : PropertyValue{target.m_type, std::move(owner), target.m_value};
}

PropertyValue MakeProfileValue(const core::TypeRegistry& types, assetmeta::CookProfile profile, std::string_view path)
{
    auto owner = std::make_shared<assetmeta::CookProfile>(std::move(profile));
    const core::TypeInfo* const type = types.Find<assetmeta::CookProfile>();
    if (type == nullptr)
    {
        return {};
    }
    const core::PropertyTarget target = PropertyValues::Find(*type, owner.get(), path);
    return target.m_type == nullptr ? PropertyValue{}
                                    : PropertyValue{target.m_type, std::move(owner), target.m_value};
}

} // namespace

CookPolicyPropertySource::CookPolicyPropertySource(const core::TypeRegistry& types,
                                                   assetmeta::CookPolicy& policy) noexcept
    : m_types(types)
    , m_policy(policy)
{
}

PropertyDescription CookPolicyPropertySource::Describe(const PropertyAddress& address) const
{
    const core::TypeInfo* type = nullptr;
    if (const auto layer = FindCookLayer(m_policy, address.m_component))
    {
        type = AssetMetaTypes::GetType(m_types, AssetMetaTypes::MakeCookSettings(layer->kind));
    }
    else if (FindProfile(m_policy, address.m_component) != nullptr)
    {
        type = m_types.Find<assetmeta::CookProfile>();
    }
    return type != nullptr ? PropertyValues::Describe(*type, address.m_path) : PropertyDescription{};
}

PropertyValue CookPolicyPropertySource::Read(PropertyObject, const PropertyAddress& address) const
{
    if (const auto* const profile = FindProfile(m_policy, address.m_component))
    {
        return MakeProfileValue(m_types, *profile, address.m_path);
    }
    const auto layer = FindCookLayer(m_policy, address.m_component);
    if (!layer)
    {
        return {};
    }
    AssetCookSettings settings =
        CookSettingsResolver::Resolve(m_types, layer->kind, AssetMetaTypes::MakeCookSettings(layer->kind), m_policy,
                                      nullptr, layer->target, layer->last);
    if (const CookSettingsPatch* const patch = FindPatch(std::as_const(m_policy), *layer))
    {
        patch->ApplyTo(m_types, settings);
    }
    return MakeSettingsValue(m_types, std::move(settings), address.m_path);
}

PropertyValue CookPolicyPropertySource::ReadDefault(const PropertyAddress& address) const
{
    if (FindProfile(m_policy, address.m_component) != nullptr)
    {
        return MakeProfileValue(m_types, {}, address.m_path);
    }
    const auto layer = FindCookLayer(m_policy, address.m_component);
    return layer ? MakeSettingsValue(m_types, AssetMetaTypes::MakeCookSettings(layer->kind), address.m_path)
                 : PropertyValue{};
}

PropertyWriteResult CookPolicyPropertySource::Write(PropertyObject, const PropertyAddress& address,
                                                    const PropertyValue& value, std::uint8_t components)
{
    if (auto* const profile = FindProfile(m_policy, address.m_component))
    {
        const core::TypeInfo* const type = m_types.Find<assetmeta::CookProfile>();
        const core::PropertyTarget target = type != nullptr ? PropertyValues::Find(*type, profile, address.m_path)
                                                            : core::PropertyTarget{};
        return target.m_type == nullptr ? PropertyWriteResult::NotFound
                                        : PropertyValues::Assign(m_types, target, value, components);
    }
    const auto layer = FindCookLayer(m_policy, address.m_component);
    if (!layer)
    {
        return PropertyWriteResult::NotFound;
    }
    CookSettingsPatch* const patch = FindPatch(m_policy, *layer);
    if (patch == nullptr || !patch->Has(address.m_path))
    {
        return PropertyWriteResult::ReadOnly;
    }
    AssetCookSettings values = patch->GetValues();
    const core::TypeInfo* const type = AssetMetaTypes::GetType(m_types, values);
    const core::PropertyTarget target = type != nullptr
        ? PropertyValues::Find(*type, AssetMetaTypes::GetData(values), address.m_path)
        : core::PropertyTarget{};
    if (target.m_type == nullptr)
    {
        return PropertyWriteResult::NotFound;
    }
    const PropertyWriteResult result = PropertyValues::Assign(m_types, target, value, components);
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

bool CookPolicyPropertySource::IsReadOnly(PropertyObject object, const PropertyAddress& address) const
{
    return CanOverride(object, address) && !IsOverridden(object, address);
}

bool CookPolicyPropertySource::CanOverride(PropertyObject, const PropertyAddress& address) const
{
    if (!FindCookLayer(m_policy, address.m_component))
    {
        return false;
    }
    const PropertyDescription description = Describe(address);
    return description && description.m_type->m_kind != core::TypeKind::Struct;
}

bool CookPolicyPropertySource::IsOverridden(PropertyObject, const PropertyAddress& address) const
{
    const auto layer = FindCookLayer(m_policy, address.m_component);
    if (!layer)
    {
        return false;
    }
    const CookSettingsPatch* const patch = FindPatch(std::as_const(m_policy), *layer);
    return patch != nullptr && patch->Has(address.m_path);
}

void CookPolicyPropertySource::SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden)
{
    if (!CanOverride(object, address) || IsOverridden(object, address) == isOverridden)
    {
        return;
    }
    const Layer layer = *FindCookLayer(m_policy, address.m_component);
    const CookSettingsPatch empty(layer.kind);
    if (isOverridden)
    {
        const AssetCookSettings inherited =
            CookSettingsResolver::Resolve(m_types, layer.kind, AssetMetaTypes::MakeCookSettings(layer.kind), m_policy,
                                          nullptr, layer.target, layer.last);
        CookSettingsPatch* patch = FindPatch(m_policy, layer);
        if (patch == nullptr)
        {
            assetmeta::CookLayers& layers =
                m_policy.m_layers.try_emplace(layer.kind, assetmeta::CookLayers{empty, {}, {}}).first->second;
            if (layer.last == CookSettingsLayer::Project)
            {
                patch = &layers.m_base;
            }
            else if (layer.last == CookSettingsLayer::ProjectPlatform)
            {
                patch = &layers.m_platforms.try_emplace(*layer.target.m_platform, empty).first->second;
            }
            else
            {
                patch = &layers.m_profiles.try_emplace(layer.target.m_profile, empty).first->second;
            }
        }
        static_cast<void>(patch->Set(m_types, address.m_path, inherited));
        return;
    }
    CookSettingsPatch* const patch = FindPatch(m_policy, layer);
    patch->Clear(address.m_path);
    // The maps have no empty patches, and the policy no importer that says nothing.
    assetmeta::CookLayers& layers = m_policy.m_layers.at(layer.kind);
    if (patch->IsEmpty() && layer.last == CookSettingsLayer::ProjectPlatform)
    {
        layers.m_platforms.erase(*layer.target.m_platform);
    }
    else if (patch->IsEmpty() && layer.last == CookSettingsLayer::ProjectProfile)
    {
        layers.m_profiles.erase(layer.target.m_profile);
    }
    if (layers.m_base.IsEmpty() && layers.m_platforms.empty() && layers.m_profiles.empty())
    {
        m_policy.m_layers.erase(layer.kind);
    }
}

std::string CookPolicyPropertySource::GetOrigin(PropertyObject object, const PropertyAddress& address) const
{
    if (!CanOverride(object, address))
    {
        return {};
    }
    if (IsOverridden(object, address))
    {
        return "Overridden here";
    }
    const Layer layer = *FindCookLayer(m_policy, address.m_component);
    switch (CookSettingsResolver::FindLayer(layer.kind, m_policy, nullptr, layer.target, address.m_path))
    {
    case CookSettingsLayer::Default: return "From: default";
    case CookSettingsLayer::Project: return "From: project";
    case CookSettingsLayer::ProjectPlatform: return "From: project, platform";
    default: return "From: project, profile " + layer.target.m_profile;
    }
}

} // namespace reality::editor
