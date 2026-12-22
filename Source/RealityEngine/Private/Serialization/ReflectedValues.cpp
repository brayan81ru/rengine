#include "Serialization/ReflectedValues.h"

#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <vector>

namespace reality::engine
{

ExpandedComponent ReflectedValues::Make(const ComponentType& type)
{
    ExpandedComponent component;
    component.m_type = &type;
    component.m_array = type.m_makeArray();
    type.m_arrayType->m_array.m_resize(component.m_array.get(), 1);
    component.m_value = type.m_arrayType->m_array.m_getElement(component.m_array.get(), 0);
    return component;
}

std::optional<ExpandedComponent> ReflectedValues::Copy(const core::TypeRegistry& types, const ComponentType& type,
                                                       const void* value)
{
    const core::ArchiveSerializer serializer(types);
    const std::vector<std::byte> archive = serializer.Write(*type.m_type, value);
    ExpandedComponent copy = Make(type);
    if (archive.empty()
        || serializer.Read(archive, *type.m_type, copy.m_value) != core::ArchiveReadResult::Success)
    {
        return std::nullopt;
    }
    return copy;
}

} // namespace reality::engine
