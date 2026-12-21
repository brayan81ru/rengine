#pragma once

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchivePropertyRecord.h>
#include <RealityCore/Serialization/BinaryReader.h>

#include "Serialization/ArchiveSchemaType.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace reality::core
{

// The schema of an archive: parsed from untrusted data, validated, and matched against the
// registry. Once parsed, every index is in range and no struct contains itself by value.
// Threads: not synchronized; a temporary of one call to ArchiveSerializer::Read.
class ArchiveSchema
{
public:
    // False if the schema is inconsistent. The counts must already be known to fit in the data.
    [[nodiscard]] bool Parse(BinaryReader& reader, std::uint32_t typeCount, std::uint32_t propertyCount);

    std::optional<std::uint32_t> FindIndex(std::uint64_t typeId) const noexcept;
    const std::vector<ArchiveSchemaType>& GetTypes() const noexcept { return m_types; }

    // Sets m_live and keeps only the useful properties. Call once, after Parse.
    void Bind(const TypeRegistry& registry);

private:
    bool ReadRecords(BinaryReader& reader, std::uint32_t typeCount, std::uint32_t propertyCount);
    bool Validate(ArchiveSchemaType& type) const;
    bool Measure(std::uint32_t index, std::uint32_t depth);
    bool IsCompatible(std::uint32_t index, const TypeInfo& live) const noexcept;

    std::vector<ArchiveSchemaType> m_types; // Sorted by id.
    std::vector<ArchivePropertyRecord> m_properties;
};

} // namespace reality::core
