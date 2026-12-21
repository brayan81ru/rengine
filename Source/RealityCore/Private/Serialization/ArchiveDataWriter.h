#pragma once

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <cstdint>

namespace reality::core
{

// Writes the object data of an archive. See ArchiveHeader.
// Threads: not synchronized; a temporary of one call to ArchiveSerializer::Write.
class ArchiveDataWriter
{
public:
    explicit ArchiveDataWriter(BinaryWriter& writer) noexcept
        : m_writer(&writer)
    {
    }

    // False if a reader would reject the value: invalid UTF-8, too deeply nested, or a non-empty
    // array of elements without data.
    [[nodiscard]] bool Write(const TypeInfo& type, const void* object) { return WriteValue(type, object, 0); }

private:
    bool WriteValue(const TypeInfo& type, const void* object, std::uint32_t depth);
    bool WriteArray(const TypeInfo& type, const void* object, std::uint32_t depth);
    bool WriteStruct(const TypeInfo& type, const void* object, std::uint32_t depth);
    void WriteRaw(const void* object, std::size_t size);

    BinaryWriter* m_writer;
};

} // namespace reality::core
