#pragma once

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <cstdint>
#include <map>

namespace reality::core
{

// Collects every type reachable from a root and writes their records. See ArchiveHeader.
// Threads: not synchronized; a temporary of one call to ArchiveSerializer::Write.
class ArchiveSchemaWriter
{
public:
    explicit ArchiveSchemaWriter(const TypeInfo& root) { Collect(root); }

    void Write(BinaryWriter& writer) const;

    std::uint32_t GetTypeCount() const noexcept { return static_cast<std::uint32_t>(m_types.size()); }
    std::uint32_t GetPropertyCount() const noexcept { return m_propertyCount; }

private:
    void Collect(const TypeInfo& type);

    std::map<std::uint64_t, const TypeInfo*> m_types; // Sorted by id, as the file requires.
    std::uint32_t m_propertyCount = 0;
};

} // namespace reality::core
