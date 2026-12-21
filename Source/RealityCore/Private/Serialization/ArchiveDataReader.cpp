#include "Serialization/ArchiveDataReader.h"

#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Utf8.h>
#include <RealityCore/Serialization/ArchiveHeader.h>

#include "Serialization/ArchiveKind.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>

namespace reality::core
{

bool ArchiveDataReader::ReadValue(std::uint32_t typeIndex, void* object, std::uint32_t depth)
{
    const ArchiveSchemaType& type = m_schema->GetTypes()[typeIndex];
    switch (type.m_record.m_kind)
    {
    case TypeKind::Bool: return ReadBool(object);
    case TypeKind::String: return ReadString(object);
    case TypeKind::Array: return ReadArray(type, object, depth);
    case TypeKind::Struct: return ReadStruct(type, object, depth);
    // Numbers, enums and vectors have a fixed size.
    default: return ReadRaw(type.m_minSize, object);
    }
}

bool ArchiveDataReader::ReadBool(void* object)
{
    std::uint8_t value = 0;
    if (!m_reader->Read(value) || value > 1)
    {
        return false;
    }
    if (object != nullptr)
    {
        *static_cast<bool*>(object) = value != 0;
    }
    return true;
}

bool ArchiveDataReader::ReadString(void* object)
{
    std::uint64_t size = 0;
    if (!m_reader->Read(size))
    {
        return false;
    }
    const auto bytes = m_reader->ReadSpan(size);
    if (!bytes)
    {
        return false;
    }
    const std::string_view text(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    if (!Utf8::IsValid(text))
    {
        return false;
    }
    if (object != nullptr)
    {
        static_cast<std::string*>(object)->assign(text);
    }
    return true;
}

bool ArchiveDataReader::ReadRaw(std::uint64_t size, void* object)
{
    const auto bytes = m_reader->ReadSpan(size);
    if (!bytes)
    {
        return false;
    }
    if (object != nullptr && !bytes->empty())
    {
        std::memcpy(object, bytes->data(), bytes->size());
    }
    return true;
}

bool ArchiveDataReader::ReadArray(const ArchiveSchemaType& type, void* object, std::uint32_t depth)
{
    std::uint64_t count = 0;
    if (depth >= ArchiveHeader::kMaxDepth || !m_reader->Read(count))
    {
        return false;
    }
    // Before resizing: every element needs data, and there must be enough of it left.
    const std::uint64_t minSize = m_schema->GetTypes()[type.m_elementIndex].m_minSize;
    if (count != 0 && (minSize == 0 || count > m_reader->GetRemaining() / minSize))
    {
        return false;
    }

    const TypeInfo* const live = object != nullptr ? type.m_live : nullptr;
    if (live != nullptr)
    {
        // The array is replaced: no element keeps values from before.
        live->m_array.m_resize(object, 0);
        live->m_array.m_resize(object, static_cast<std::size_t>(count));
    }
    for (std::uint64_t index = 0; index < count; ++index)
    {
        void* const element =
            live != nullptr ? live->m_array.m_getElement(object, static_cast<std::size_t>(index)) : nullptr;
        if (!ReadValue(type.m_elementIndex, element, depth + 1))
        {
            return false;
        }
    }
    return true;
}

bool ArchiveDataReader::ReadStruct(const ArchiveSchemaType& type, void* object, std::uint32_t depth)
{
    if (object == nullptr && type.m_minSize == 0)
    {
        return true; // Nothing to consume; walking it could take exponential time.
    }
    if (depth >= ArchiveHeader::kMaxDepth)
    {
        return false;
    }
    for (const ArchiveSchemaProperty& property : type.m_properties)
    {
        if (object != nullptr && property.m_retyped != nullptr)
        {
            WarnRetyped(*type.m_live, property);
        }
        void* const member =
            object != nullptr && property.m_live != nullptr ? property.m_live->GetPointer(object) : nullptr;
        if (!ReadValue(property.m_typeIndex, member, depth + 1))
        {
            return false;
        }
    }

    if (object != nullptr && type.m_live->m_upgrade != nullptr && type.m_record.m_version < type.m_live->m_version)
    {
        type.m_live->m_upgrade(object, type.m_record.m_version);
    }
    return true;
}

void ArchiveDataReader::WarnRetyped(const TypeInfo& type, const ArchiveSchemaProperty& property)
{
    if (std::find(m_warned.begin(), m_warned.end(), &property) != m_warned.end())
    {
        return;
    }
    m_warned.push_back(&property);
    REALITY_LOG(LogCore, Warning, "Archive: property '{}.{}' was skipped because its type changed", type.m_name,
                property.m_retyped->m_name);
}

} // namespace reality::core
