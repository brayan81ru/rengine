#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityEditor/Assets/EditedAssetMeta.h>
#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <vector>

namespace reality::editor
{

// The settings of the assets of an AssetMetaDocument for the common inspector. All of the same importer.
//
// PropertyAddress::m_component is the layer:
//   "Import"               AssetMeta::m_import. Always editable, without overrides.
//   "Cook"                 The base of AssetMeta::m_cook.
//   "Platform/macos"       The one of a platform.
//   "Profile/Demo"         The one of a profile of the CookPolicy.
// m_path is the one of the setting: "Clusters.GroupSize".
//
// In the cooking layers, Read gives the value that would be cooked up to that layer (CookSettingsResolver), also if it is
// inherited, and ReadDefault the one of the importer. A value that is overridden in that layer is read as the layer says it,
// even if the size limit of a profile caps what is cooked, so that undo loses nothing; GetLimit says it. A write that leaves settings that SettingsValidator does not accept is
// Rejected.
//
// Ownership: AssetMetaDocument, which outlives it. Threads: the Game Thread.
class AssetMetaPropertySource final : public IPropertySource, public IPropertyOverrides
{
public:
    // types: with AssetMetaTypes, frozen. defaults: of the importer. All must outlive it.
    AssetMetaPropertySource(const core::TypeRegistry& types, const assetmeta::CookPolicy& policy,
                            const assetmeta::AssetCookSettings& defaults, std::vector<EditedAssetMeta>& assets) noexcept;

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override; // If it is inherited.

    bool CanOverride(PropertyObject object, const PropertyAddress& address) const override;
    bool IsOverridden(PropertyObject object, const PropertyAddress& address) const override;
    void SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden) override;
    std::string GetOrigin(PropertyObject object, const PropertyAddress& address) const override;
    std::string GetLimit(PropertyObject object, const PropertyAddress& address) const override;

private:
    const core::TypeRegistry& m_types;
    const assetmeta::CookPolicy& m_policy;
    const assetmeta::AssetCookSettings& m_defaults;
    std::vector<EditedAssetMeta>& m_assets;
};

} // namespace reality::editor
