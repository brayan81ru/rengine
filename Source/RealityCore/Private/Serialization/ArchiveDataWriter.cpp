#include "Serialization/ArchiveDataWriter.h"

#include <RealityCore/Platform/Utf8.h>
#include <RealityCore/Serialization/ArchiveHeader.h>

#include "Serialization/ArchiveKind.h"

#include <span>
#include <string>

namespace reality::core
{

void ArchiveDataWriter::WriteRaw(const void* object, std::size_t size)
{
    m_writer->WriteBytes(std::span(static_cast<const std::byte*>(object), size));
}

bool ArchiveDataWriter::WriteValue(const TypeInfo& type, const void* object, std::uint32_t depth)
{
    switch (type.m_kind)
    {
    case TypeKind::Bool: m_writer->Write<std::uint8_t>(*static_cast<const bool*>(object) ? 1 : 0); return true;
    case TypeKind::String:
    {
        const std::string& text = *static_cast<const std::string*>(object);
        if (!Utf8::IsValid(text))
        {
            return false;
        }
        m_writer->WriteString(text);
        return true;
    }
    case TypeKind::Enum:
        if (!ArchiveKind::IsInteger(type.m_elementType->m_kind))
        {
            return false;
        }
        WriteRaw(object, ArchiveKind::GetScalarSize(type.m_elementType->m_kind));
        return true;
    case TypeKind::Vector:
        WriteRaw(object, type.m_elementCount * ArchiveKind::GetScalarSize(type.m_elementType->m_kind));
        return true;
    case TypeKind::Array: return WriteArray(type, object, depth);
    case TypeKind::Struct: return WriteStruct(type, object, depth);
    default: WriteRaw(object, ArchiveKind::GetScalarSize(type.m_kind)); return true;
    }
}

bool ArchiveDataWriter::WriteArray(const TypeInfo& type, const void* object, std::uint32_t depth)
{
    if (depth >= ArchiveHeader::kMaxDepth)
    {
        return false;
    }
    const std::size_t count = type.m_array.m_getSize(object);
    m_writer->Write<std::uint64_t>(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::size_t before = m_writer->GetSize();
        if (!WriteValue(*type.m_elementType, type.m_array.m_getConstElement(object, index), depth + 1)
            || m_writer->GetSize() == before)
        {
            return false;
        }
    }
    return true;
}

bool ArchiveDataWriter::WriteStruct(const TypeInfo& type, const void* object, std::uint32_t depth)
{
    if (depth >= ArchiveHeader::kMaxDepth)
    {
        return false;
    }
    for (const PropertyInfo& property : type.m_properties)
    {
        if (!property.m_isDeprecated && !WriteValue(*property.m_type, property.GetPointer(object), depth + 1))
        {
            return false;
        }
    }
    return true;
}

} // namespace reality::core
