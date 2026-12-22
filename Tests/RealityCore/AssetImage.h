#pragma once

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Formats/AssetSectionRecord.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Builds the container of .rmesh, .rmat and manifests for the tests, without the code of the cooker, and
// damages it.
class AssetImage
{
public:
    static constexpr std::uint32_t kRequired = reality::core::AssetSectionRecord::kFlagRequired;

    // Replaces the section of that type and index, if any. An empty one is written too: a reader must reject it.
    void Set(std::uint32_t type, std::uint32_t index, std::uint32_t stride, std::span<const std::byte> data,
             std::uint32_t flags = kRequired);

    template <class T, class Type>
    void SetArray(Type type, const std::vector<T>& elements, std::uint32_t index = 0)
    {
        Set(static_cast<std::uint32_t>(type), index, static_cast<std::uint32_t>(sizeof(T)),
            std::as_bytes(std::span(elements)));
    }

    void Remove(std::uint32_t type, std::uint32_t index = 0);

    std::vector<std::byte> Build(std::uint32_t magic, std::uint16_t version) const;

    // The bytes in memory aligned as the readers ask, of exactly their size.
    static reality::core::AssetBuffer ToBuffer(std::span<const std::byte> bytes);

    // Recomputes the hashes of the sections and of the table of a built file, where the sizes still allow it, so
    // that what was changed reaches the checks behind the hashes.
    static void Rehash(std::vector<std::byte>& file);

    // The record i of the table of a built file.
    static reality::core::AssetSectionRecord GetRecord(const std::vector<std::byte>& file, std::size_t i);
    // Writes it and recomputes the hash of the table only.
    static void SetRecord(std::vector<std::byte>& file, std::size_t i, const reality::core::AssetSectionRecord& record);

private:
    struct Section
    {
        reality::core::AssetSectionRecord record;
        std::vector<std::byte> data;
    };

    std::vector<Section> m_sections; // Sorted by (type, index).
};
