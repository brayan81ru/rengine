#include <RealityCore/Serialization/ArchiveElements.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include "Serialization/ArchiveDataReader.h"
#include "Serialization/ArchiveDocument.h"

#include <cstring>
#include <map>
#include <utility>

namespace reality::core
{

namespace
{

// An archive whose header, schema and data are right.
struct Checked
{
    ArchiveDocument m_document;
    std::span<const std::byte> m_data;

    bool Open(std::span<const std::byte> archive)
    {
        if (m_document.Open(archive) != ArchiveReadResult::Success)
        {
            return false;
        }
        m_data = archive.subspan(static_cast<std::size_t>(m_document.m_header.m_dataOffset));
        BinaryReader reader(m_data);
        ArchiveDataReader values(m_document.m_schema, reader);
        return values.Read(m_document.m_root, nullptr) && reader.GetRemaining() == 0;
    }
};

// The bytes of each element of an archive of an array.
struct CheckedArray : Checked
{
    std::vector<std::span<const std::byte>> m_elements;

    bool Open(std::span<const std::byte> archive)
    {
        if (!Checked::Open(archive))
        {
            return false;
        }
        const ArchiveSchemaType& root = m_document.m_schema.GetTypes()[m_document.m_root];
        BinaryReader reader(m_data);
        std::uint64_t count = 0;
        if (root.m_record.m_kind != TypeKind::Array || !reader.Read(count))
        {
            return false;
        }
        ArchiveDataReader values(m_document.m_schema, reader);
        for (std::uint64_t index = 0; index < count; ++index)
        {
            const std::size_t start = reader.GetPosition();
            if (!values.Read(root.m_elementIndex, nullptr))
            {
                return false;
            }
            m_elements.push_back(m_data.subspan(start, reader.GetPosition() - start));
        }
        return true;
    }
};

// Header and schema: all but the data. Two archives with the same have the same types.
bool HasSameSchema(const ArchiveHeader& header, std::span<const std::byte> archive, const ArchiveHeader& otherHeader,
                   std::span<const std::byte> other) noexcept
{
    return header.m_rootTypeId == otherHeader.m_rootTypeId && header.m_typeCount == otherHeader.m_typeCount
        && header.m_propertyCount == otherHeader.m_propertyCount
        && std::memcmp(archive.data() + sizeof(ArchiveHeader), other.data() + sizeof(ArchiveHeader),
                       static_cast<std::size_t>(header.m_dataOffset) - sizeof(ArchiveHeader))
        == 0;
}

// The archive of an array with those elements and the schema of source.
std::vector<std::byte> Build(const ArchiveHeader& sourceHeader, std::span<const std::byte> source,
                             std::span<const std::span<const std::byte>> elements)
{
    BinaryWriter writer;
    writer.WriteBytes(source.first(static_cast<std::size_t>(sourceHeader.m_dataOffset)));
    writer.Write(static_cast<std::uint64_t>(elements.size()));
    for (const std::span<const std::byte> element : elements)
    {
        writer.WriteBytes(element);
    }
    std::vector<std::byte> archive = writer.Take();

    ArchiveHeader header = sourceHeader;
    header.m_fileSize = archive.size();
    header.m_dataSize = archive.size() - header.m_dataOffset;
    header.m_contentHash = Fnv1a64::Hash(std::span<const std::byte>(archive).subspan(sizeof(ArchiveHeader)));
    std::memcpy(archive.data(), &header, sizeof(ArchiveHeader));
    return archive;
}

// Walks the data of a checked archive, looking for the values of one type.
class ValueWalker
{
public:
    ValueWalker(const ArchiveSchema& schema, std::uint32_t target, std::span<std::byte> data,
                const std::function<void(std::span<std::byte>)>& function)
        : m_schema(schema)
        , m_data(data)
        , m_reader(data)
        , m_skipper(schema, m_reader)
        , m_function(function)
        , m_target(target)
        , m_contains(schema.GetTypes().size(), kUnknown)
    {
    }

    bool HasFixedSize(std::uint32_t index) const
    {
        const ArchiveSchemaType& type = m_schema.GetTypes()[index];
        if (type.m_record.m_kind == TypeKind::String || type.m_record.m_kind == TypeKind::Array)
        {
            return false;
        }
        for (const ArchiveSchemaProperty& property : type.m_properties)
        {
            if (!HasFixedSize(property.m_typeIndex))
            {
                return false;
            }
        }
        return true;
    }

    // The data is checked, so nothing can fail.
    void Walk(std::uint32_t index)
    {
        const ArchiveSchemaType& type = m_schema.GetTypes()[index];
        if (index == m_target)
        {
            const std::size_t start = m_reader.GetPosition();
            const auto size = static_cast<std::size_t>(type.m_minSize);
            static_cast<void>(m_reader.ReadSpan(size));
            m_function(m_data.subspan(start, size));
        }
        else if (!Contains(index))
        {
            static_cast<void>(m_skipper.Read(index, nullptr));
        }
        else if (type.m_record.m_kind == TypeKind::Array)
        {
            std::uint64_t count = 0;
            static_cast<void>(m_reader.Read(count));
            for (std::uint64_t element = 0; element < count; ++element)
            {
                Walk(type.m_elementIndex);
            }
        }
        else
        {
            for (const ArchiveSchemaProperty& property : type.m_properties)
            {
                Walk(property.m_typeIndex);
            }
        }
    }

private:
    static constexpr std::int8_t kUnknown = -1;

    // Whether there may be values of the target inside. Remembered: structs may repeat their members many times.
    bool Contains(std::uint32_t index)
    {
        if (index == m_target)
        {
            return true;
        }
        if (m_contains[index] == kUnknown)
        {
            m_contains[index] = 0; // Arrays may contain their own type.
            const ArchiveSchemaType& type = m_schema.GetTypes()[index];
            bool contains = type.m_record.m_kind == TypeKind::Array && Contains(type.m_elementIndex);
            for (const ArchiveSchemaProperty& property : type.m_properties)
            {
                contains = Contains(property.m_typeIndex) || contains;
            }
            m_contains[index] = contains ? 1 : 0;
        }
        return m_contains[index] != 0;
    }

    const ArchiveSchema& m_schema;
    std::span<std::byte> m_data;
    BinaryReader m_reader;
    ArchiveDataReader m_skipper;
    const std::function<void(std::span<std::byte>)>& m_function;
    std::uint32_t m_target;
    std::vector<std::int8_t> m_contains;
};

} // namespace

std::optional<std::uint64_t> ArchiveElements::GetCount(std::span<const std::byte> archive)
{
    CheckedArray array;
    if (!array.Open(archive))
    {
        return std::nullopt;
    }
    return array.m_elements.size();
}

std::optional<std::vector<std::vector<std::byte>>> ArchiveElements::Split(std::span<const std::byte> archive)
{
    CheckedArray array;
    if (!array.Open(archive))
    {
        return std::nullopt;
    }
    std::vector<std::vector<std::byte>> archives;
    archives.reserve(array.m_elements.size());
    for (const std::span<const std::byte>& element : array.m_elements)
    {
        archives.push_back(Build(array.m_document.m_header, archive, {&element, 1}));
    }
    return archives;
}

std::vector<std::byte> ArchiveElements::Gather(std::span<const ArchiveElementRef> elements)
{
    // Each archive is checked once.
    std::map<std::pair<const std::byte*, std::size_t>, CheckedArray> arrays;
    std::vector<std::span<const std::byte>> gathered;
    gathered.reserve(elements.size());
    const CheckedArray* first = nullptr;
    std::span<const std::byte> firstArchive;
    for (const ArchiveElementRef& element : elements)
    {
        const auto [found, isNew] = arrays.try_emplace({element.m_archive.data(), element.m_archive.size()});
        CheckedArray& array = found->second;
        if (isNew)
        {
            if (!array.Open(element.m_archive)
                || (first != nullptr
                    && !HasSameSchema(first->m_document.m_header, firstArchive, array.m_document.m_header,
                                      element.m_archive)))
            {
                return {};
            }
            if (first == nullptr)
            {
                first = &array;
                firstArchive = element.m_archive;
            }
        }
        if (element.m_index >= array.m_elements.size())
        {
            return {};
        }
        gathered.push_back(array.m_elements[static_cast<std::size_t>(element.m_index)]);
    }
    if (first == nullptr)
    {
        return {};
    }
    return Build(first->m_document.m_header, firstArchive, gathered);
}

bool ArchiveElements::ForEachValue(std::span<std::byte> archive, TypeId type,
                                   const std::function<void(std::span<std::byte> value)>& function)
{
    Checked checked;
    if (!checked.Open(archive))
    {
        return false;
    }
    const ArchiveDocument& document = checked.m_document;
    const std::optional<std::uint32_t> target = document.m_schema.FindIndex(type.m_value);
    if (!target)
    {
        return true; // There cannot be any.
    }
    ValueWalker walker(document.m_schema, *target,
                       archive.subspan(static_cast<std::size_t>(document.m_header.m_dataOffset)), function);
    if (!walker.HasFixedSize(*target))
    {
        return false;
    }
    if (document.m_schema.GetTypes()[*target].m_minSize != 0)
    {
        walker.Walk(document.m_root);
        const std::uint64_t hash = Fnv1a64::Hash(std::span<const std::byte>(archive).subspan(sizeof(ArchiveHeader)));
        std::memcpy(archive.data() + offsetof(ArchiveHeader, m_contentHash), &hash, sizeof(hash));
    }
    return true;
}

} // namespace reality::core
