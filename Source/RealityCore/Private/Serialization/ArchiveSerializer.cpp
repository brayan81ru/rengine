#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Serialization/ArchiveHeader.h>
#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include "Serialization/ArchiveDataReader.h"
#include "Serialization/ArchiveDataWriter.h"
#include "Serialization/ArchiveDocument.h"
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

    ArchiveDocument document;
    if (const ArchiveReadResult opened = document.Open(data); opened != ArchiveReadResult::Success)
    {
        return opened;
    }
    ArchiveSchema& schema = document.m_schema;
    const std::uint32_t root = document.m_root;
    BinaryReader reader(data.subspan(static_cast<std::size_t>(document.m_header.m_dataOffset)));

    schema.Bind(*m_registry);
    if (schema.GetTypes()[root].m_live != &type)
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
    if (!values.Read(root, object) || reader.GetRemaining() != 0)
    {
        return ArchiveReadResult::Corrupt;
    }
    return ArchiveReadResult::Success;
}

} // namespace reality::core
