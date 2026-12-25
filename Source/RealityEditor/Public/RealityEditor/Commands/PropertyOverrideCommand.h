#pragma once

#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyObject.h>

#include <cstddef>
#include <vector>

namespace reality::editor
{

class IPropertyOverrides;
class IPropertySource;

// Overrides a property in some objects, or stops doing it. To stop, it keeps the values, which Undo gives back.
class PropertyOverrideCommand final : public IEditCommand
{
public:
    struct Change
    {
        PropertyObject object{};
        std::vector<std::byte> value{}; // Of core::ArchiveSerializer. Only if it was overridden before.
    };

    // Does it, in the objects that are not like that yet. source and overrides: of the same document; they must outlive it.
    PropertyOverrideCommand(IPropertySource& source, IPropertyOverrides& overrides, PropertyAddress address,
                            const std::vector<PropertyObject>& objects, bool isOverridden);

    void Undo() override;
    void Redo() override;
    std::size_t GetByteSize() const noexcept override;

private:
    IPropertySource& m_source;
    IPropertyOverrides& m_overrides;
    PropertyAddress m_address;
    std::vector<Change> m_changes;
    bool m_isOverridden;
};

} // namespace reality::editor
