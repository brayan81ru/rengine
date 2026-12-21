#pragma once

#include <RealityCore/Reflection/TypeKind.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A type in the schema of an archive. See ArchiveHeader.
struct ArchiveTypeRecord
{
    std::uint64_t m_typeId = 0;
    std::uint64_t m_elementTypeId = 0; // Enum, Vector and Array. Zero otherwise.
    std::uint32_t m_elementCount = 0; // Vector.
    std::uint32_t m_version = 0; // TypeInfo::m_version when it was written.
    std::uint32_t m_firstProperty = 0; // Struct: index of its first ArchivePropertyRecord.
    std::uint32_t m_propertyCount = 0; // Struct. Deprecated properties are not included.
    TypeKind m_kind = TypeKind::Struct; // Validate it before using it as an enum.
    std::uint8_t m_reserved[7] = {}; // Zero.
};

static_assert(sizeof(ArchiveTypeRecord) == 40);
static_assert(alignof(ArchiveTypeRecord) == 8);
static_assert(offsetof(ArchiveTypeRecord, m_kind) == 32);
static_assert(std::is_trivially_copyable_v<ArchiveTypeRecord> && std::is_standard_layout_v<ArchiveTypeRecord>);

} // namespace reality::core
