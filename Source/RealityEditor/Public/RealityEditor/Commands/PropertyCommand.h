#pragma once

#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyObject.h>

#include <cstddef>
#include <vector>

namespace reality::editor
{

class IPropertySource;

// A new value of a property in some objects, of any source. Normally made by PropertyEditSession.
class PropertyCommand final : public IEditCommand
{
public:
    struct Change
    {
        PropertyObject object{};
        std::vector<std::byte> before{}; // Of core::ArchiveSerializer, the whole value.
        std::vector<std::byte> after{};
    };

    // source: must outlive it.
    PropertyCommand(IPropertySource& source, PropertyAddress address, std::vector<Change> changes);

    void Undo() override;
    void Redo() override;
    std::size_t GetByteSize() const noexcept override;

private:
    IPropertySource& m_source;
    PropertyAddress m_address;
    std::vector<Change> m_changes;
};

} // namespace reality::editor
