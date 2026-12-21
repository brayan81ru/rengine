#pragma once

#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A property in the schema of an archive. See ArchiveHeader.
struct ArchivePropertyRecord
{
    std::uint64_t m_nameHash = 0; // PropertyInfo::m_nameHash.
    std::uint64_t m_typeId = 0; // Must be present in the schema.
};

static_assert(sizeof(ArchivePropertyRecord) == 16);
static_assert(alignof(ArchivePropertyRecord) == 8);
static_assert(std::is_trivially_copyable_v<ArchivePropertyRecord>
              && std::is_standard_layout_v<ArchivePropertyRecord>);

} // namespace reality::core
