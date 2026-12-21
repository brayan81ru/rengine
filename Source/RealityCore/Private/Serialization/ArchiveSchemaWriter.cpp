#include "Serialization/ArchiveSchemaWriter.h"

#include <RealityCore/Serialization/ArchivePropertyRecord.h>
#include <RealityCore/Serialization/ArchiveTypeRecord.h>

#include <span>

namespace reality::core
{

void ArchiveSchemaWriter::Collect(const TypeInfo& type)
{
    if (!m_types.emplace(type.m_id.m_value, &type).second)
    {
        return;
    }
    if (type.m_elementType != nullptr)
    {
        Collect(*type.m_elementType);
    }
    for (const PropertyInfo& property : type.m_properties)
    {
        if (!property.m_isDeprecated)
        {
            ++m_propertyCount;
            Collect(*property.m_type);
        }
    }
}

void ArchiveSchemaWriter::Write(BinaryWriter& writer) const
{
    std::uint32_t firstProperty = 0;
    for (const auto& [id, type] : m_types)
    {
        ArchiveTypeRecord record;
        record.m_typeId = id;
        record.m_elementTypeId = type->m_elementType != nullptr ? type->m_elementType->m_id.m_value : 0;
        record.m_elementCount = type->m_elementCount;
        record.m_version = type->m_version;
        record.m_kind = type->m_kind;
        if (type->m_kind == TypeKind::Struct)
        {
            record.m_firstProperty = firstProperty;
            for (const PropertyInfo& property : type->m_properties)
            {
                record.m_propertyCount += property.m_isDeprecated ? 0U : 1U;
            }
            firstProperty += record.m_propertyCount;
        }
        writer.WriteBytes(std::as_bytes(std::span(&record, 1)));
    }

    for (const auto& [id, type] : m_types)
    {
        for (const PropertyInfo& property : type->m_properties)
        {
            if (!property.m_isDeprecated)
            {
                const ArchivePropertyRecord record{property.m_nameHash, property.m_type->m_id.m_value};
                writer.WriteBytes(std::as_bytes(std::span(&record, 1)));
            }
        }
    }
}

} // namespace reality::core
