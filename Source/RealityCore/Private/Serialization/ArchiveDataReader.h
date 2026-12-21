#pragma once

#include <RealityCore/Serialization/BinaryReader.h>

#include "Serialization/ArchiveSchema.h"

#include <cstdint>
#include <vector>

namespace reality::core
{

// Loads, or skips, the object data of an archive as described by a bound schema.
// Threads: not synchronized; a temporary of one call to ArchiveSerializer::Read.
class ArchiveDataReader
{
public:
    ArchiveDataReader(const ArchiveSchema& schema, BinaryReader& reader) noexcept
        : m_schema(&schema)
        , m_reader(&reader)
    {
    }

    // object must be of the type bound to typeIndex. False if the data is invalid.
    [[nodiscard]] bool Read(std::uint32_t typeIndex, void* object) { return ReadValue(typeIndex, object, 0); }

private:
    // A null object skips the value, still validating it.
    bool ReadValue(std::uint32_t typeIndex, void* object, std::uint32_t depth);
    bool ReadBool(void* object);
    bool ReadString(void* object);
    bool ReadRaw(std::uint64_t size, void* object);
    bool ReadArray(const ArchiveSchemaType& type, void* object, std::uint32_t depth);
    bool ReadStruct(const ArchiveSchemaType& type, void* object, std::uint32_t depth);
    // Logs, the first time only, that a property is skipped because its type changed.
    void WarnRetyped(const TypeInfo& type, const ArchiveSchemaProperty& property);

    const ArchiveSchema* m_schema;
    BinaryReader* m_reader;
    std::vector<const ArchiveSchemaProperty*> m_warned; // Empty unless some type changed.
};

} // namespace reality::core
