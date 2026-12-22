#include <RealityCore/Assets/AssetContainer.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstring>
#include <tuple>

namespace reality::core
{
namespace
{

const AssetSectionRule* FindRule(std::span<const AssetSectionRule> rules, std::uint32_t type) noexcept
{
    const auto found = std::find_if(rules.begin(), rules.end(),
                                    [type](const AssetSectionRule& rule) { return rule.m_type == type; });
    return found != rules.end() ? &*found : nullptr;
}

// Step 4 of the validation: the table describes a file without gaps nor overlaps.
AssetReadResult CheckTable(std::span<const AssetSectionRecord> sections, std::uint64_t fileSize) noexcept
{
    constexpr std::uint64_t kAlignment = AssetFileHeader::kSectionAlignment;
    std::uint64_t end = sizeof(AssetFileHeader) + sections.size() * sizeof(AssetSectionRecord);
    const AssetSectionRecord* previous = nullptr;
    for (const AssetSectionRecord& section : sections)
    {
        if (section.m_type == 0 ||
            (previous != nullptr &&
             std::tie(previous->m_type, previous->m_index) >= std::tie(section.m_type, section.m_index)))
        {
            return AssetReadResult::Corrupt;
        }
        if ((section.m_flags & ~AssetSectionRecord::kKnownFlags) != 0)
        {
            return AssetReadResult::UnsupportedFeature;
        }
        if (section.m_stride == 0 || section.m_size == 0 || section.m_size % section.m_stride != 0)
        {
            return AssetReadResult::Corrupt;
        }
        // end is at most fileSize, the size of an array in memory: aligning it cannot overflow.
        const std::uint64_t offset = (end + kAlignment - 1) / kAlignment * kAlignment;
        if (section.m_offset != offset || offset > fileSize || section.m_size > fileSize - offset)
        {
            return AssetReadResult::Corrupt;
        }
        end = offset + section.m_size;
        previous = &section;
    }
    return end == fileSize ? AssetReadResult::Success : AssetReadResult::Corrupt;
}

} // namespace

AssetReadResult AssetContainer::Open(std::span<const std::byte> file, std::uint32_t magic, std::uint16_t version,
                                     std::span<const AssetSectionRule> knownSections,
                                     AssetContainer& container) noexcept
{
    REALITY_ASSERT(reinterpret_cast<std::uintptr_t>(file.data()) % AssetFileHeader::kSectionAlignment == 0);

    AssetFileHeader header;
    if (file.size() < sizeof(header))
    {
        return AssetReadResult::WrongFormat;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    if (header.m_magic != magic)
    {
        return AssetReadResult::WrongFormat;
    }
    if (header.m_formatVersion != version)
    {
        return AssetReadResult::UnsupportedVersion;
    }
    if (header.m_headerSize != sizeof(header) || header.m_fileSize != file.size())
    {
        return AssetReadResult::Corrupt;
    }

    const std::uint64_t tableBytes = std::uint64_t{header.m_sectionCount} * sizeof(AssetSectionRecord);
    if (header.m_sectionCount == 0 || tableBytes > file.size() - sizeof(header))
    {
        return AssetReadResult::Corrupt;
    }
    const auto table = file.subspan(sizeof(header), static_cast<std::size_t>(tableBytes));
    if (Fnv1a64::Hash(table) != header.m_tableHash)
    {
        return AssetReadResult::Corrupt;
    }
    // Aligned: the file is, and the header has a multiple of the alignment of a record.
    const std::span<const AssetSectionRecord> sections{reinterpret_cast<const AssetSectionRecord*>(table.data()),
                                                       header.m_sectionCount};
    if (const AssetReadResult result = CheckTable(sections, file.size()); result != AssetReadResult::Success)
    {
        return result;
    }

    for (const AssetSectionRecord& section : sections)
    {
        const AssetSectionRule* const rule = FindRule(knownSections, section.m_type);
        if (rule == nullptr)
        {
            if ((section.m_flags & AssetSectionRecord::kFlagRequired) != 0)
            {
                return AssetReadResult::UnsupportedFeature;
            }
        }
        else if ((rule->m_stride != 0 && section.m_stride != rule->m_stride) || section.m_index >= rule->m_indexCount)
        {
            return AssetReadResult::Corrupt;
        }
    }

    for (const AssetSectionRecord& section : sections)
    {
        if (FindRule(knownSections, section.m_type) != nullptr &&
            Fnv1a64::Hash(file.subspan(static_cast<std::size_t>(section.m_offset),
                                       static_cast<std::size_t>(section.m_size))) != section.m_hash)
        {
            return AssetReadResult::Corrupt;
        }
    }

    container.m_file = file;
    container.m_sections = sections;
    return AssetReadResult::Success;
}

const AssetSectionRecord* AssetContainer::Find(std::uint32_t type, std::uint32_t index) const noexcept
{
    const auto found = std::lower_bound(m_sections.begin(), m_sections.end(), std::tie(type, index),
                                        [](const AssetSectionRecord& section, const auto& key) {
                                            return std::tie(section.m_type, section.m_index) < key;
                                        });
    return found != m_sections.end() && found->m_type == type && found->m_index == index ? &*found : nullptr;
}

} // namespace reality::core
