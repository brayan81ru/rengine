#pragma once

#include <RealityCore/Assets/AssetSectionRule.h>
#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetSectionRecord.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace reality::core
{

// The sections of a file with an AssetFileHeader: the part of the validation that all those formats share.
// The view of each format, such as MeshView, is built on it.
//
// Ownership: none; the file must outlive it and the spans it returns. It never allocates.
// Threads: immutable once open.
class AssetContainer
{
public:
    AssetContainer() noexcept = default;

    // Steps 1 to 6 of "Validación" in docs/formats/README.md, in that order. The hashes are those of the known
    // sections: the unknown ones are skipped. A known one with an m_index out of its rule is Corrupt.
    // The container only changes on Success.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, std::uint32_t magic,
                                              std::uint16_t version, std::span<const AssetSectionRule> knownSections,
                                              AssetContainer& container) noexcept;

    // nullptr if the file does not have it.
    const AssetSectionRecord* Find(std::uint32_t type, std::uint32_t index = 0) const noexcept;

    // section: from Find.
    std::span<const std::byte> GetBytes(const AssetSectionRecord& section) const noexcept
    {
        return m_file.subspan(static_cast<std::size_t>(section.m_offset), static_cast<std::size_t>(section.m_size));
    }

    // The elements of a section, or empty if the file does not have it. T must be the type that the stride of
    // its rule was taken from. Section: the enum of the format, such as MeshSection.
    template <class T, class Section>
        requires std::is_enum_v<Section> && std::same_as<std::underlying_type_t<Section>, std::uint32_t>
    std::span<const T> GetArray(Section type, std::uint32_t index = 0) const noexcept
    {
        static_assert(std::is_trivially_copyable_v<T> && alignof(T) <= AssetFileHeader::kSectionAlignment);
        const AssetSectionRecord* const section = Find(static_cast<std::uint32_t>(type), index);
        if (section == nullptr)
        {
            return {};
        }
        const std::span<const std::byte> bytes = GetBytes(*section);
        return {reinterpret_cast<const T*>(bytes.data()), bytes.size() / sizeof(T)};
    }

private:
    std::span<const std::byte> m_file;
    std::span<const AssetSectionRecord> m_sections; // Sorted by (m_type, m_index).
};

} // namespace reality::core
