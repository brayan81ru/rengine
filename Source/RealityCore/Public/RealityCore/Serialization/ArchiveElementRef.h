#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::core
{

// An element of an archive of an array. See ArchiveElements. It does not own the archive.
struct ArchiveElementRef
{
    std::span<const std::byte> m_archive;
    std::uint64_t m_index = 0;
};

} // namespace reality::core
