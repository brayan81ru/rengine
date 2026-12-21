#pragma once

#include <RealityCore/Reflection/TypeKind.h>
#include <RealityCore/Serialization/ArchiveHeader.h>
#include <RealityCore/Serialization/ArchivePropertyRecord.h>
#include <RealityCore/Serialization/ArchiveTypeRecord.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

// Builds an archive by hand, following the layout documented in ArchiveHeader, to test the reader
// against files that the writer cannot produce.
class ArchiveImage
{
public:
    // Member name and type name.
    using Members = std::vector<std::pair<std::string_view, std::string_view>>;

    ArchiveImage& Scalar(std::string_view name, reality::core::TypeKind kind);
    // Enum, Vector or Array.
    ArchiveImage& Composite(std::string_view name, reality::core::TypeKind kind, std::string_view element,
                            std::uint32_t count = 0);
    ArchiveImage& Struct(std::string_view name, const Members& members, std::uint32_t version = 1);

    reality::core::BinaryWriter& Data() noexcept { return m_data; }

    std::vector<std::byte> Build(std::string_view root) const;

    // Recomputes the content hash, so that altered bytes reach the validation behind it.
    static void Rehash(std::vector<std::byte>& archive);

private:
    struct Type
    {
        reality::core::ArchiveTypeRecord m_record;
        std::vector<reality::core::ArchivePropertyRecord> m_properties;
    };

    std::map<std::uint64_t, Type> m_types;
    reality::core::BinaryWriter m_data;
};
