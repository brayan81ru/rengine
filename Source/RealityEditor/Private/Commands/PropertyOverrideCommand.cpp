#include <RealityEditor/Commands/PropertyOverrideCommand.h>

#include "../Properties/PropertyValues.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <ranges>
#include <utility>

namespace reality::editor
{

PropertyOverrideCommand::PropertyOverrideCommand(IPropertySource& source, IPropertyOverrides& overrides,
                                                 PropertyAddress address, const std::vector<PropertyObject>& objects,
                                                 bool isOverridden)
    : m_source(source)
    , m_overrides(overrides)
    , m_address(std::move(address))
    , m_isOverridden(isOverridden)
{
    for (const PropertyObject object : objects)
    {
        if (m_overrides.IsOverridden(object, m_address) == isOverridden)
        {
            continue;
        }
        Change change{.object = object};
        if (!isOverridden)
        {
            if (const PropertyValue value = m_source.Read(object, m_address))
            {
                change.value = PropertyValues::Archive(m_source.GetTypes(), *value.m_type, value.m_value);
            }
        }
        m_overrides.SetOverridden(object, m_address, isOverridden);
        m_changes.push_back(std::move(change));
    }
}

void PropertyOverrideCommand::Undo()
{
    for (const Change& change : std::views::reverse(m_changes))
    {
        m_overrides.SetOverridden(change.object, m_address, !m_isOverridden);
        if (!m_isOverridden)
        {
            const PropertyValue value = PropertyValues::FromArchive(m_source, m_address, change.value);
            const bool isWritten =
                value && m_source.Write(change.object, m_address, value) == PropertyWriteResult::Success;
            REALITY_ASSERT(isWritten);
            static_cast<void>(isWritten);
        }
    }
}

void PropertyOverrideCommand::Redo()
{
    for (const Change& change : m_changes)
    {
        m_overrides.SetOverridden(change.object, m_address, m_isOverridden);
    }
}

std::size_t PropertyOverrideCommand::GetByteSize() const noexcept
{
    std::size_t size = sizeof(*this) + m_address.m_component.size() + m_address.m_path.size();
    for (const Change& change : m_changes)
    {
        size += sizeof(Change) + change.value.size();
    }
    return size;
}

} // namespace reality::editor
