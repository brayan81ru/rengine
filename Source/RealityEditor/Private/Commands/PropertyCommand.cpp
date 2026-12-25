#include <RealityEditor/Commands/PropertyCommand.h>

#include "../Properties/PropertyValues.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <ranges>
#include <utility>

namespace reality::editor
{
namespace
{

void Write(IPropertySource& source, const PropertyAddress& address, PropertyObject object,
           const std::vector<std::byte>& archive)
{
    const PropertyValue value = PropertyValues::FromArchive(source, address, archive);
    const bool isWritten = value && source.Write(object, address, value) == PropertyWriteResult::Success;
    REALITY_ASSERT(isWritten);
    static_cast<void>(isWritten);
}

} // namespace

PropertyCommand::PropertyCommand(IPropertySource& source, PropertyAddress address, std::vector<Change> changes)
    : m_source(source)
    , m_address(std::move(address))
    , m_changes(std::move(changes))
{
}

void PropertyCommand::Undo()
{
    for (const Change& change : std::views::reverse(m_changes))
    {
        Write(m_source, m_address, change.object, change.before);
    }
}

void PropertyCommand::Redo()
{
    for (const Change& change : m_changes)
    {
        Write(m_source, m_address, change.object, change.after);
    }
}

std::size_t PropertyCommand::GetByteSize() const noexcept
{
    std::size_t size = sizeof(*this) + m_address.m_component.size() + m_address.m_path.size();
    for (const Change& change : m_changes)
    {
        size += sizeof(Change) + change.before.size() + change.after.size();
    }
    return size;
}

} // namespace reality::editor
