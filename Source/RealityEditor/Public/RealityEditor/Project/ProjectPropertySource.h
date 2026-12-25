#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/CVarPropertySource.h>
#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

struct ProjectSettingsData;

// The settings of a ProjectSettingsDocument for the common inspector. A single object, PropertyObject{}.
//
// PropertyAddress::m_component, always with m_path empty:
//   "Name"             std::string. Rejected if core::ProjectFile::IsValidName does not accept it.
//   "Layer/3"          std::string. Rejected if another layer has the name. Empty: without name.
//   "CVar/r.Bloom"     A CVar, of its own type. Described as in CVarPropertySource, but a StartupOnly one is not read only.
//
// The CVars are the only ones that are inherited (IPropertyOverrides): overridden means that the Project layer has a value.
// Read gives that one or, without it, the default one, never the one of a stronger layer; GetLimit says which layer hides it
// and with which value, as that is what is used. GetOrigin says "From: default" or "From: project".
//
// The tags are not here: ProjectSettingsDocument::AddTag and RemoveTag.
//
// Ownership: ProjectSettingsDocument, which outlives it. It never writes the registry. Threads: the Game Thread.
class ProjectPropertySource final : public IPropertySource, public IPropertyOverrides
{
public:
    static constexpr std::string_view kName = "Name";
    static constexpr std::string_view kLayerPrefix = "Layer/";
    static constexpr std::string_view kCVarPrefix = "CVar/";

    // Both must outlive it.
    ProjectPropertySource(core::CVarRegistry& cvars, ProjectSettingsData& data);

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override; // A CVar that is inherited.

    bool CanOverride(PropertyObject object, const PropertyAddress& address) const override; // The CVars.
    bool IsOverridden(PropertyObject object, const PropertyAddress& address) const override;
    void SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden) override;
    std::string GetOrigin(PropertyObject object, const PropertyAddress& address) const override;
    std::string GetLimit(PropertyObject object, const PropertyAddress& address) const override;

private:
    core::CVarRegistry& m_cvars;
    ProjectSettingsData& m_data;
    core::TypeRegistry m_types; // The built-in ones, frozen.
    CVarPropertySource m_descriptions; // Only for Describe.
    mutable std::map<std::string, core::Metadata, std::less<>> m_metadata; // Made by Describe. Its elements do not move.
};

} // namespace reality::editor
