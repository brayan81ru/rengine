#pragma once

#include <RealityCore/Reflection/Metadata.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <functional>
#include <map>
#include <string>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

// The CVars, so that their panel uses the same drawers as the components. A single object, PropertyObject{}.
//
// It writes the Runtime layer; CVarFlags::StartupOnly is read only. Its metadata come from the help and from CVarRange. The
// CVars are not a part of any document: whoever edits them calls Write directly, without undo.
//
// Ownership: the panel of the CVars. The registry must outlive it. Threads: the Game Thread.
class CVarPropertySource final : public IPropertySource
{
public:
    explicit CVarPropertySource(core::CVarRegistry& cvars);

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override;

private:
    struct Entry
    {
        std::string name{};
        core::Metadata metadata{};
    };

    core::CVarRegistry& m_cvars;
    core::TypeRegistry m_types; // The built-in ones, frozen.
    mutable std::map<std::string, Entry, std::less<>> m_entries; // Made by Describe. Its elements do not move.
};

} // namespace reality::editor
