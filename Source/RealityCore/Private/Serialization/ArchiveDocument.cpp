#include "Serialization/ArchiveDocument.h"

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Serialization/ArchivePropertyRecord.h>
#include <RealityCore/Serialization/ArchiveTypeRecord.h>
#include <RealityCore/Serialization/BinaryReader.h>

#include <optional>

namespace reality::core
{

ArchiveReadResult ArchiveDocument::Open(std::span<const std::byte> archive)
{
    BinaryReader reader(archive);
    if (!reader.ReadBytes(std::as_writable_bytes(std::span(&m_header, 1))) || m_header.m_magic != ArchiveHeader::kMagic)
    {
        return ArchiveReadResult::NotAnArchive;
    }
    if (m_header.m_formatVersion != ArchiveHeader::kFormatVersion)
    {
        return ArchiveReadResult::UnsupportedFormat;
    }

    // The counts are 32 bits, so this cannot overflow.
    const std::uint64_t schemaSize = std::uint64_t{m_header.m_typeCount} * sizeof(ArchiveTypeRecord)
                                     + std::uint64_t{m_header.m_propertyCount} * sizeof(ArchivePropertyRecord);
    if (m_header.m_headerSize != sizeof(ArchiveHeader) || m_header.m_fileSize != archive.size()
        || m_header.m_schemaOffset != sizeof(ArchiveHeader) || schemaSize > reader.GetRemaining()
        || m_header.m_dataOffset != sizeof(ArchiveHeader) + schemaSize
        || m_header.m_dataSize != archive.size() - m_header.m_dataOffset
        || m_header.m_contentHash != Fnv1a64::Hash(archive.subspan(sizeof(ArchiveHeader))))
    {
        return ArchiveReadResult::Corrupt;
    }

    if (!m_schema.Parse(reader, m_header.m_typeCount, m_header.m_propertyCount))
    {
        return ArchiveReadResult::Corrupt;
    }
    const std::optional<std::uint32_t> root = m_schema.FindIndex(m_header.m_rootTypeId);
    if (!root)
    {
        return ArchiveReadResult::Corrupt;
    }
    m_root = *root;
    return ArchiveReadResult::Success;
}

} // namespace reality::core
