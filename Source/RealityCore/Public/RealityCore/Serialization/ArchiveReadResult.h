#pragma once

#include <cstdint>

namespace reality::core
{

enum class ArchiveReadResult : std::uint8_t
{
    Success,
    NotAnArchive, // Too short for a header, or wrong magic.
    UnsupportedFormat, // Written with another ArchiveHeader::kFormatVersion.
    Corrupt, // Wrong size or hash, or an inconsistent schema or data.
    WrongRootType, // It holds an object of another type.
    NewerType, // Some type was written with a version newer than the registered one.
    UnregisteredType, // The requested type is not in the registry.
};

} // namespace reality::core
