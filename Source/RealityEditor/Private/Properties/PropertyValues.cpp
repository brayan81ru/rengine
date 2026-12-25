#include "PropertyValues.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEditor/Properties/IPropertySource.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEngine/Serialization/ComponentType.h>

#include <cstring>

namespace reality::editor
{

PropertyDescription PropertyValues::Describe(const core::TypeInfo& type, std::string_view path) noexcept
{
    const core::TypeInfo* current = &type;
    PropertyDescription description{&type, &type.m_metadata, type.m_name};
    while (!path.empty())
    {
        const std::size_t dot = path.find('.');
        const std::string_view name = path.substr(0, dot);
        path = dot == std::string_view::npos ? std::string_view() : path.substr(dot + 1);
        const core::PropertyInfo* found = nullptr;
        if (current->m_kind == core::TypeKind::Struct)
        {
            for (const core::PropertyInfo& property : current->m_properties)
            {
                if (!property.m_isDeprecated && property.m_name == name)
                {
                    found = &property;
                    break;
                }
            }
        }
        if (found == nullptr)
        {
            return {};
        }
        current = found->m_type;
        description = {current, &found->m_metadata, found->m_name};
    }
    return description;
}

core::PropertyTarget PropertyValues::Find(const core::TypeInfo& type, void* object, std::string_view path) noexcept
{
    return path.empty() ? core::PropertyTarget{&type, object} : core::PropertyPath::Find(type, object, path);
}

std::vector<std::byte> PropertyValues::Archive(const core::TypeRegistry& types, const core::TypeInfo& type,
                                               const void* value)
{
    return core::ArchiveSerializer(types).Write(type, value);
}

bool PropertyValues::Read(const core::TypeRegistry& types, const std::vector<std::byte>& archive,
                          const core::TypeInfo& type, void* value)
{
    return core::ArchiveSerializer(types).Read(archive, type, value) == core::ArchiveReadResult::Success;
}

bool PropertyValues::Copy(const core::TypeRegistry& types, const core::TypeInfo& type, const void* from, void* to)
{
    const std::vector<std::byte> archive = Archive(types, type, from);
    return !archive.empty() && Read(types, archive, type, to);
}

PropertyWriteResult PropertyValues::Assign(const core::TypeRegistry& types, core::PropertyTarget target,
                                           const PropertyValue& value, std::uint8_t components)
{
    REALITY_ASSERT(value.m_type == target.m_type);
    if (value.m_type != target.m_type)
    {
        return PropertyWriteResult::Rejected;
    }
    const core::TypeInfo& type = *target.m_type;
    if (type.m_kind == core::TypeKind::Vector && components != IPropertySource::kAllComponents)
    {
        const std::size_t size = type.m_elementType->m_size;
        for (std::uint32_t i = 0; i < type.m_elementCount && i < 8; ++i)
        {
            if ((components & (1u << i)) != 0)
            {
                std::memcpy(static_cast<std::byte*>(target.m_value) + i * size,
                            static_cast<const std::byte*>(value.m_value) + i * size, size);
            }
        }
        return PropertyWriteResult::Success;
    }
    return Copy(types, type, value.m_value, target.m_value) ? PropertyWriteResult::Success
                                                            : PropertyWriteResult::Rejected;
}

PropertyValue PropertyValues::MakeComponent(const engine::ComponentType& component)
{
    std::shared_ptr<void> owner = component.m_makeArray();
    const core::ArrayAccess& array = component.m_arrayType->m_array;
    array.m_resize(owner.get(), 1);
    void* const value = array.m_getElement(owner.get(), 0);
    return {component.m_type, std::move(owner), value};
}

PropertyValue PropertyValues::FromArchive(const IPropertySource& source, const PropertyAddress& address,
                                          const std::vector<std::byte>& archive)
{
    PropertyValue value = source.ReadDefault(address);
    if (!value || !Read(source.GetTypes(), archive, *value.m_type, value.m_value))
    {
        return {};
    }
    return value;
}

} // namespace reality::editor
