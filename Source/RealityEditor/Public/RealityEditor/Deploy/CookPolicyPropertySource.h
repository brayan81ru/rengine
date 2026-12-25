#pragma once

#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <string>

namespace reality::assetmeta
{
struct CookPolicy;
}

namespace reality::editor
{

// The deployment profiles and the settings by type of a CookPolicyDocument for the common inspector. A single object,
// PropertyObject{}.
//
// PropertyAddress::m_component, with the names of AssetImporterKinds, CookPlatforms and CookProfile:
//   "Profile/Demo"                 A CookProfile, reflected, without its name: "Platform", and the options that Tickets 20.2
//                                  and E.28a add. The name is of CookPolicyDocument::RenameProfile.
//   "Texture/Cook"                 The settings of the project for an importer, in every target.
//   "Texture/Platform/macos"       Those for a platform.
//   "Texture/Profile/Demo"         Those for a profile, whose size limits also cap what an asset says.
// m_path is the one of the setting: "MaxDimension".
//
// As AssetMetaPropertySource, but one level above: Read gives what is cooked up to that layer for an asset without settings of
// its own (CookSettingsResolver without asset), and only the settings can be overridden. A write that SettingsValidator does
// not accept is Rejected.
//
// Ownership: CookPolicyDocument, which outlives it. Threads: the Game Thread.
class CookPolicyPropertySource final : public IPropertySource, public IPropertyOverrides
{
public:
    // types: with AssetMetaTypes, frozen. Both must outlive it.
    CookPolicyPropertySource(const core::TypeRegistry& types, assetmeta::CookPolicy& policy) noexcept;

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

private:
    const core::TypeRegistry& m_types;
    assetmeta::CookPolicy& m_policy;
};

} // namespace reality::editor
