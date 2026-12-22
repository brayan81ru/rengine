#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a manifest. Never reuse nor renumber a value: append.
// All have m_index zero and kFlagRequired.
enum class ManifestSection : std::uint32_t
{
    Entries = 1, // ManifestEntry[], strictly increasing by id. At least one.
    Dependencies = 2, // AssetId[], see ManifestEntry. Absent if there are none.
    Strings = 3, // UTF-8 bytes. See FileString.
};

} // namespace reality::core
