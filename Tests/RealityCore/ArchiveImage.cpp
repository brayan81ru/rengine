#include "ArchiveImage.h"

#include <RealityCore/Hash/Fnv1a64.h>

#include <cstring>
#include <span>

using namespace reality::core;

ArchiveImage& ArchiveImage::Scalar(std::string_view name, TypeKind kind)
{
    Type& type = m_types[Fnv1a64::Hash(name)];
    type.m_record.m_typeId = Fnv1a64::Hash(name);
    type.m_record.m_kind = kind;
    type.m_record.m_version = 1;
    return *this;
}

ArchiveImage& ArchiveImage::Composite(std::string_view name, TypeKind kind, std::string_view element,
                                      std::uint32_t count)
{
    Scalar(name, kind);
    ArchiveTypeRecord& record = m_types[Fnv1a64::Hash(name)].m_record;
    record.m_elementTypeId = Fnv1a64::Hash(element);
    record.m_elementCount = count;
    return *this;
}

ArchiveImage& ArchiveImage::Struct(std::string_view name, const Members& members, std::uint32_t version)
{
    Scalar(name, TypeKind::Struct);
    Type& type = m_types[Fnv1a64::Hash(name)];
    type.m_record.m_version = version;
    for (const auto& [member, memberType] : members)
    {
        type.m_properties.push_back({Fnv1a64::Hash(member), Fnv1a64::Hash(memberType)});
    }
    return *this;
}

std::vector<std::byte> ArchiveImage::Build(std::string_view root) const
{
    BinaryWriter body;
    std::uint32_t propertyCount = 0;
    for (const auto& [id, type] : m_types)
    {
        ArchiveTypeRecord record = type.m_record;
        if (record.m_kind == TypeKind::Struct)
        {
            record.m_firstProperty = propertyCount;
            record.m_propertyCount = static_cast<std::uint32_t>(type.m_properties.size());
            propertyCount += record.m_propertyCount;
        }
        body.WriteBytes(std::as_bytes(std::span(&record, 1)));
    }
    for (const auto& [id, type] : m_types)
    {
        body.WriteBytes(std::as_bytes(std::span(type.m_properties)));
    }

    BinaryWriter data = m_data;
    const std::vector<std::byte> values = data.Take();
    ArchiveHeader header;
    header.m_rootTypeId = Fnv1a64::Hash(root);
    header.m_schemaOffset = sizeof(ArchiveHeader);
    header.m_typeCount = static_cast<std::uint32_t>(m_types.size());
    header.m_propertyCount = propertyCount;
    header.m_dataOffset = sizeof(ArchiveHeader) + body.GetSize();
    header.m_dataSize = values.size();
    header.m_fileSize = header.m_dataOffset + header.m_dataSize;
    body.WriteBytes(values);

    BinaryWriter archive;
    archive.WriteBytes(std::as_bytes(std::span(&header, 1)));
    archive.WriteBytes(body.Take());
    std::vector<std::byte> bytes = archive.Take();
    Rehash(bytes);
    return bytes;
}

void ArchiveImage::Rehash(std::vector<std::byte>& archive)
{
    if (archive.size() < sizeof(ArchiveHeader))
    {
        return;
    }
    const std::uint64_t hash = Fnv1a64::Hash(std::span<const std::byte>(archive).subspan(sizeof(ArchiveHeader)));
    std::memcpy(archive.data() + offsetof(ArchiveHeader, m_contentHash), &hash, sizeof(hash));
}
