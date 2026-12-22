#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Serialization/ArchiveHeader.h>
#include <RealityCore/Serialization/ArchivePropertyRecord.h>
#include <RealityCore/Serialization/ArchiveTypeRecord.h>
#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include "Serialization/ArchiveDataReader.h"
#include "Serialization/ArchiveDataWriter.h"
#include "Serialization/ArchiveSchema.h"
#include "Serialization/ArchiveSchemaWriter.h"

#include <cstdint>
#include <cstring>

namespace reality::core
{

std::vector<std::byte> ArchiveSerializer::Write(const TypeInfo& type, const void* object) const
{
    REALITY_ASSERT_MSG(m_registry->IsFrozen(), "Freeze the registry before serializing");

    const ArchiveSchemaWriter schema(type);
    ArchiveHeader header;
    header.m_rootTypeId = type.m_id.m_value;
    header.m_schemaOffset = sizeof(ArchiveHeader);
    header.m_typeCount = schema.GetTypeCount();
    header.m_propertyCount = schema.GetPropertyCount();

    BinaryWriter writer;
    writer.WriteBytes(std::as_bytes(std::span(&header, 1))); // Room for it.
    schema.Write(writer);
    header.m_dataOffset = writer.GetSize();
    if (!ArchiveDataWriter(writer).Write(type, object))
    {
        return {};
    }

    std::vector<std::byte> archive = writer.Take();
    header.m_fileSize = archive.size();
    header.m_dataSize = archive.size() - header.m_dataOffset;
    header.m_contentHash = Fnv1a64::Hash(std::span<const std::byte>(archive).subspan(sizeof(ArchiveHeader)));
    std::memcpy(archive.data(), &header, sizeof(ArchiveHeader));
    return archive;
}

ArchiveReadResult ArchiveSerializer::Read(std::span<const std::byte> data, const TypeInfo& type, void* object) const
{
    REALITY_ASSERT_MSG(m_registry->IsFrozen(), "Freeze the registry before serializing");

    ArchiveHeader header;
    BinaryReader reader(data);
    if (!reader.ReadBytes(std::as_writable_bytes(std::span(&header, 1))) || header.m_magic != ArchiveHeader::kMagic)
    {
        return ArchiveReadResult::NotAnArchive;
    }
    if (header.m_formatVersion != ArchiveHeader::kFormatVersion)
    {
        return ArchiveReadResult::UnsupportedFormat;
    }

    // The counts are 32 bits, so this cannot overflow.
    const std::uint64_t schemaSize = std::uint64_t{header.m_typeCount} * sizeof(ArchiveTypeRecord)
                                     + std::uint64_t{header.m_propertyCount} * sizeof(ArchivePropertyRecord);
    if (header.m_headerSize != sizeof(ArchiveHeader) || header.m_fileSize != data.size()
        || header.m_schemaOffset != sizeof(ArchiveHeader) || schemaSize > reader.GetRemaining()
        || header.m_dataOffset != sizeof(ArchiveHeader) + schemaSize
        || header.m_dataSize != data.size() - header.m_dataOffset
        || header.m_contentHash != Fnv1a64::Hash(data.subspan(sizeof(ArchiveHeader))))
    {
        return ArchiveReadResult::Corrupt;
    }

    ArchiveSchema schema;
    if (!schema.Parse(reader, header.m_typeCount, header.m_propertyCount))
    {
        return ArchiveReadResult::Corrupt;
    }
    const std::optional<std::uint32_t> root = schema.FindIndex(header.m_rootTypeId);
    if (!root)
    {
        return ArchiveReadResult::Corrupt;
    }

    schema.Bind(*m_registry);
    if (schema.GetTypes()[*root].m_live != &type)
    {
        return ArchiveReadResult::WrongRootType;
    }
    for (const ArchiveSchemaType& stored : schema.GetTypes())
    {
        const TypeInfo* const registered = m_registry->Find(TypeId{stored.m_record.m_typeId});
        if (registered != nullptr && stored.m_record.m_version > registered->m_version)
        {
            return ArchiveReadResult::NewerType;
        }
    }

    ArchiveDataReader values(schema, reader);
    if (!values.Read(*root, object) || reader.GetRemaining() != 0)
    {
        return ArchiveReadResult::Corrupt;
    }
    return ArchiveReadResult::Success;
}

} // namespace reality::core
