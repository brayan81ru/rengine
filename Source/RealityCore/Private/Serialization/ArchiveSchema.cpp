#include "Serialization/ArchiveSchema.h"

#include <RealityCore/Serialization/ArchiveHeader.h>

#include "Serialization/ArchiveKind.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <span>

namespace reality::core
{

bool ArchiveSchema::ReadRecords(BinaryReader& reader, std::uint32_t typeCount, std::uint32_t propertyCount)
{
    m_types.resize(typeCount);
    std::uint64_t previousId = 0;
    std::uint64_t nextProperty = 0;
    for (ArchiveSchemaType& type : m_types)
    {
        ArchiveTypeRecord& record = type.m_record;
        if (!reader.ReadBytes(std::as_writable_bytes(std::span(&record, 1))))
        {
            return false;
        }
        // Strictly increasing ids: unique and never zero.
        if (record.m_typeId <= previousId || record.m_version == 0
            || !std::all_of(std::begin(record.m_reserved), std::end(record.m_reserved),
                            [](std::uint8_t value) { return value == 0; }))
        {
            return false;
        }
        previousId = record.m_typeId;

        // Property ranges follow one another, so they cannot overlap.
        const bool isStruct = record.m_kind == TypeKind::Struct;
        if (record.m_firstProperty != (isStruct ? nextProperty : 0)
            || (isStruct ? record.m_propertyCount > propertyCount - nextProperty : record.m_propertyCount != 0))
        {
            return false;
        }
        nextProperty += record.m_propertyCount;
    }

    m_properties.resize(propertyCount);
    return nextProperty == propertyCount && reader.ReadBytes(std::as_writable_bytes(std::span(m_properties)));
}

std::optional<std::uint32_t> ArchiveSchema::FindIndex(std::uint64_t typeId) const noexcept
{
    const auto found = std::lower_bound(m_types.begin(), m_types.end(), typeId,
                                        [](const ArchiveSchemaType& type, std::uint64_t id)
                                        { return type.m_record.m_typeId < id; });
    if (found == m_types.end() || found->m_record.m_typeId != typeId)
    {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(found - m_types.begin());
}

// Checks what depends on the kind, and fills m_elementIndex and m_properties.
bool ArchiveSchema::Validate(ArchiveSchemaType& type) const
{
    const ArchiveTypeRecord& record = type.m_record;
    const TypeKind kind = record.m_kind;
    if (kind < TypeKind::Bool || kind > TypeKind::Struct)
    {
        return false;
    }
    if ((kind == TypeKind::Vector) != (record.m_elementCount != 0))
    {
        return false;
    }

    const bool hasElement = kind == TypeKind::Enum || kind == TypeKind::Vector || kind == TypeKind::Array;
    if (!hasElement)
    {
        if (record.m_elementTypeId != 0)
        {
            return false;
        }
    }
    else
    {
        const std::optional<std::uint32_t> element = FindIndex(record.m_elementTypeId);
        if (!element)
        {
            return false;
        }
        type.m_elementIndex = *element;
        const TypeKind elementKind = m_types[*element].m_record.m_kind;
        if ((kind == TypeKind::Enum && !ArchiveKind::IsInteger(elementKind))
            || (kind == TypeKind::Vector && !ArchiveKind::IsNumber(elementKind)))
        {
            return false;
        }
    }

    std::vector<std::uint64_t> names;
    names.reserve(record.m_propertyCount);
    type.m_properties.reserve(record.m_propertyCount);
    for (std::uint32_t offset = 0; offset < record.m_propertyCount; ++offset)
    {
        const ArchivePropertyRecord& property = m_properties[record.m_firstProperty + offset];
        const std::optional<std::uint32_t> propertyType = FindIndex(property.m_typeId);
        if (!propertyType)
        {
            return false;
        }
        names.push_back(property.m_nameHash);
        type.m_properties.push_back(ArchiveSchemaProperty{*propertyType, nullptr, nullptr});
    }
    std::sort(names.begin(), names.end());
    return std::adjacent_find(names.begin(), names.end()) == names.end();
}

// Computes m_minSize and m_height. A struct that reaches itself by value recurses past the depth
// limit and is rejected, which also bounds this recursion.
bool ArchiveSchema::Measure(std::uint32_t index, std::uint32_t depth)
{
    ArchiveSchemaType& type = m_types[index];
    switch (type.m_record.m_kind)
    {
    case TypeKind::String:
    case TypeKind::Array: type.m_minSize = sizeof(std::uint64_t); return true;
    case TypeKind::Enum:
        type.m_minSize = ArchiveKind::GetScalarSize(m_types[type.m_elementIndex].m_record.m_kind);
        return true;
    case TypeKind::Vector:
        type.m_minSize = std::uint64_t{type.m_record.m_elementCount}
                         * ArchiveKind::GetScalarSize(m_types[type.m_elementIndex].m_record.m_kind);
        return true;
    case TypeKind::Struct: break;
    default: type.m_minSize = ArchiveKind::GetScalarSize(type.m_record.m_kind); return true;
    }

    if (type.m_height != 0)
    {
        return true; // Already measured.
    }
    if (depth >= ArchiveHeader::kMaxDepth)
    {
        return false;
    }

    std::uint64_t size = 0;
    std::uint32_t height = 1;
    for (const ArchiveSchemaProperty& property : type.m_properties)
    {
        if (!Measure(property.m_typeIndex, depth + 1))
        {
            return false;
        }
        const ArchiveSchemaType& member = m_types[property.m_typeIndex];
        const std::uint64_t room = std::numeric_limits<std::uint64_t>::max() - size;
        size += std::min(member.m_minSize, room);
        if (member.m_record.m_kind == TypeKind::Struct)
        {
            height = std::max(height, member.m_height + 1);
        }
    }
    type.m_minSize = size;
    type.m_height = height;
    return height <= ArchiveHeader::kMaxDepth;
}

bool ArchiveSchema::Parse(BinaryReader& reader, std::uint32_t typeCount, std::uint32_t propertyCount)
{
    if (!ReadRecords(reader, typeCount, propertyCount))
    {
        return false;
    }
    for (ArchiveSchemaType& type : m_types)
    {
        if (!Validate(type))
        {
            return false;
        }
    }
    for (std::uint32_t index = 0; index < typeCount; ++index)
    {
        if (!Measure(index, 0))
        {
            return false;
        }
    }
    return true;
}

// Recurses only along the std::vector nesting of a C++ type, which is finite.
bool ArchiveSchema::IsCompatible(std::uint32_t index, const TypeInfo& live) const noexcept
{
    const ArchiveTypeRecord& record = m_types[index].m_record;
    if (record.m_kind != live.m_kind || record.m_typeId != live.m_id.m_value
        || record.m_elementCount != live.m_elementCount)
    {
        return false;
    }
    if (live.m_elementType == nullptr)
    {
        return true;
    }
    return IsCompatible(m_types[index].m_elementIndex, *live.m_elementType);
}

void ArchiveSchema::Bind(const TypeRegistry& registry)
{
    for (std::uint32_t index = 0; index < m_types.size(); ++index)
    {
        const TypeInfo* const live = registry.Find(TypeId{m_types[index].m_record.m_typeId});
        m_types[index].m_live = live != nullptr && IsCompatible(index, *live) ? live : nullptr;
    }

    for (ArchiveSchemaType& type : m_types)
    {
        if (type.m_record.m_kind != TypeKind::Struct)
        {
            continue;
        }
        if (type.m_live != nullptr)
        {
            for (std::size_t offset = 0; offset < type.m_properties.size(); ++offset)
            {
                const std::uint64_t name = m_properties[type.m_record.m_firstProperty + offset].m_nameHash;
                ArchiveSchemaProperty& property = type.m_properties[offset];
                const ArchiveSchemaType& stored = m_types[property.m_typeIndex];
                for (const PropertyInfo& candidate : type.m_live->m_properties)
                {
                    if (candidate.m_nameHash == name)
                    {
                        (stored.m_live == candidate.m_type ? property.m_live : property.m_retyped) = &candidate;
                        break;
                    }
                }
            }
        }
        // Without this, an array of structs with many empty members would cost quadratic time.
        std::erase_if(type.m_properties,
                      [this](const ArchiveSchemaProperty& property)
                      {
                          return property.m_live == nullptr && property.m_retyped == nullptr
                                 && m_types[property.m_typeIndex].m_minSize == 0;
                      });
    }
}

} // namespace reality::core
