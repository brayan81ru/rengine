#pragma once

#include <RealityCore/Serialization/ArchiveHeader.h>
#include <RealityCore/Serialization/ArchiveReadResult.h>

#include "Serialization/ArchiveSchema.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::core
{

// The header and the schema of an archive, parsed and checked. The data is not: ArchiveDataReader does it.
// Threads: not synchronized; a temporary of one operation.
struct ArchiveDocument
{
    ArchiveHeader m_header;
    ArchiveSchema m_schema;
    std::uint32_t m_root = 0; // Index of the type of the root in the schema.

    // archive is untrusted. NotAnArchive, UnsupportedFormat or Corrupt if it cannot be used.
    [[nodiscard]] ArchiveReadResult Open(std::span<const std::byte> archive);
};

} // namespace reality::core
