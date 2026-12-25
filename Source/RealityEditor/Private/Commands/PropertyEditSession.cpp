#include <RealityEditor/Commands/PropertyEditSession.h>

#include "../Properties/PropertyValues.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Commands/PropertyCommand.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditorUI/Widgets/EditResult.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

std::vector<std::byte> ArchiveOf(const PropertyHandle& property, PropertyObject object)
{
    IPropertySource& source = property.GetSource();
    const PropertyValue value = source.Read(object, property.GetAddress());
    return value ? PropertyValues::Archive(source.GetTypes(), *value.m_type, value.m_value) : std::vector<std::byte>();
}

std::string MakeLabel(const PropertyHandle& property)
{
    const PropertyDescription description = property.Describe();
    std::string_view name = description.m_name;
    if (description)
    {
        const auto found = description.m_metadata->find(core::PropertyMetadata::kDisplayName);
        if (found != description.m_metadata->end())
        {
            if (const std::string* const text = std::get_if<std::string>(&found->second))
            {
                name = *text;
            }
        }
    }
    return "Edit " + std::string(name);
}

// The first failure is kept.
void Keep(PropertyWriteResult& result, PropertyWriteResult next) noexcept
{
    if (result == PropertyWriteResult::Success)
    {
        result = next;
    }
}

} // namespace

PropertyWriteResult PropertyEditSession::Apply(const PropertyHandle& property, const editorui::EditResult& result,
                                               const PropertyValue& value)
{
    PropertyWriteResult written = PropertyWriteResult::Success;
    const auto write = [this, &written, &property, &value, &result] {
        for (const PropertyObject object : property.GetObjects())
        {
            Keep(written, Set(object, value, result.changedComponents));
        }
    };
    const bool wasOpen = IsEditing(property);
    if (wasOpen)
    {
        m_isAlive = true;
        if (result.changed)
        {
            write();
        }
        if (result.cancelled)
        {
            Cancel();
        }
        else if (result.finished)
        {
            Finish();
        }
    }
    if (result.started)
    {
        Begin(property);
        if (!wasOpen)
        {
            if (result.changed)
            {
                write();
            }
            if (result.cancelled)
            {
                Cancel();
            }
            else if (result.finished)
            {
                Finish();
            }
        }
    }
    return written;
}

void PropertyEditSession::Begin(const PropertyHandle& property, std::string label)
{
    Finish();
    m_label = label.empty() ? MakeLabel(property) : std::move(label);
    m_before.clear();
    m_before.reserve(property.GetObjects().size());
    for (const PropertyObject object : property.GetObjects())
    {
        m_before.push_back(ArchiveOf(property, object));
    }
    m_property = property;
    m_isAlive = true;
}

PropertyWriteResult PropertyEditSession::Set(PropertyObject object, const PropertyValue& value,
                                             std::uint8_t components)
{
    REALITY_ASSERT(m_property);
    if (!m_property)
    {
        return PropertyWriteResult::NotFound;
    }
    REALITY_ASSERT(std::ranges::find(m_property->GetObjects(), object) != m_property->GetObjects().end());
    m_isAlive = true;
    if (m_property->IsReadOnly())
    {
        return PropertyWriteResult::ReadOnly;
    }
    return m_property->GetSource().Write(object, m_property->GetAddress(), value, components);
}

void PropertyEditSession::Finish()
{
    if (!m_property)
    {
        return;
    }
    std::vector<PropertyCommand::Change> changes;
    const std::span<const PropertyObject> objects = m_property->GetObjects();
    for (std::size_t i = 0; i < objects.size(); ++i)
    {
        std::vector<std::byte> after = ArchiveOf(*m_property, objects[i]);
        if (!m_before[i].empty() && !after.empty() && after != m_before[i])
        {
            changes.push_back({objects[i], std::move(m_before[i]), std::move(after)});
        }
    }
    if (!changes.empty())
    {
        auto command = std::make_unique<PropertyCommand>(m_property->GetSource(), m_property->GetAddress(),
                                                         std::move(changes));
        // Inside of a step of the caller, it is a part of it.
        if (m_history.IsOpen())
        {
            m_history.Add(std::move(command));
        }
        else
        {
            m_history.Push(m_label, std::move(command));
        }
    }
    m_property.reset();
    m_before.clear();
}

void PropertyEditSession::Cancel()
{
    if (!m_property)
    {
        return;
    }
    IPropertySource& source = m_property->GetSource();
    const std::span<const PropertyObject> objects = m_property->GetObjects();
    // The last one first: a mobility may only be valid in the reverse order.
    for (std::size_t i = objects.size(); i-- > 0;)
    {
        const PropertyValue value = m_before[i].empty()
            ? PropertyValue{}
            : PropertyValues::FromArchive(source, m_property->GetAddress(), m_before[i]);
        if (value)
        {
            static_cast<void>(source.Write(objects[i], m_property->GetAddress(), value));
        }
    }
    m_property.reset();
    m_before.clear();
}

PropertyWriteResult PropertyEditSession::SetOnce(const PropertyHandle& property, const PropertyValue& value,
                                                 std::string label)
{
    Begin(property, std::move(label));
    PropertyWriteResult result = PropertyWriteResult::Success;
    for (const PropertyObject object : property.GetObjects())
    {
        Keep(result, Set(object, value));
    }
    Finish();
    return result;
}

void PropertyEditSession::EndFrame()
{
    if (!m_isAlive)
    {
        Finish();
    }
    m_isAlive = false;
}

} // namespace reality::editor
