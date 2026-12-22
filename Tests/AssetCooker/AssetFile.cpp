#include "AssetFile.h"

#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <span>

using reality::core::AssetFileHeader;
using reality::core::AssetSectionRecord;
using reality::core::Fnv1a64;

AssetFile::AssetFile(std::vector<std::byte> bytes, std::uint32_t magic, std::uint16_t version)
    : m_bytes(std::move(bytes))
{
    const std::span<const std::byte> data(m_bytes);
    AssetFileHeader header;
    if (data.size() < sizeof(header))
    {
        m_error = "shorter than the header";
        return;
    }
    std::memcpy(&header, data.data(), sizeof(header));
    if (header.m_magic != magic || header.m_formatVersion != version || header.m_headerSize != 32 ||
        header.m_fileSize != data.size() || header.m_reserved != 0 || header.m_sectionCount == 0 ||
        header.m_sectionCount > (data.size() - sizeof(header)) / sizeof(AssetSectionRecord))
    {
        m_error = "wrong header";
        return;
    }
    const auto table = data.subspan(sizeof(header), header.m_sectionCount * sizeof(AssetSectionRecord));
    if (Fnv1a64::Hash(table) != header.m_tableHash)
    {
        m_error = "wrong table hash";
        return;
    }
    std::uint64_t end = sizeof(header) + table.size();
    std::pair<std::uint32_t, std::uint32_t> previous{0, 0};
    for (std::uint32_t i = 0; i < header.m_sectionCount; ++i)
    {
        AssetSectionRecord record;
        std::memcpy(&record, table.data() + i * sizeof(record), sizeof(record));
        const std::pair<std::uint32_t, std::uint32_t> key{record.m_type, record.m_index};
        const std::uint64_t aligned = (end + 15) / 16 * 16;
        if (record.m_type == 0 || (i > 0 && key <= previous) || (record.m_flags & ~AssetSectionRecord::kKnownFlags) ||
            record.m_stride == 0 || record.m_size == 0 || record.m_size % record.m_stride != 0 ||
            record.m_offset != aligned || record.m_offset > data.size() || record.m_size > data.size() - record.m_offset)
        {
            m_error = "wrong section record";
            return;
        }
        for (std::uint64_t padding = end; padding < aligned; ++padding)
        {
            if (data[static_cast<std::size_t>(padding)] != std::byte{0})
            {
                m_error = "padding is not zero";
                return;
            }
        }
        if (Fnv1a64::Hash(data.subspan(static_cast<std::size_t>(record.m_offset),
                                       static_cast<std::size_t>(record.m_size))) != record.m_hash)
        {
            m_error = "wrong section hash";
            return;
        }
        previous = key;
        end = record.m_offset + record.m_size;
        m_sections.emplace(key, record);
    }
    if (end != data.size())
    {
        m_error = "data after the last section";
    }
}

bool AssetFile::Has(std::uint32_t type, std::uint32_t index) const
{
    return m_sections.contains({type, index});
}

std::uint32_t AssetFile::GetFlags(std::uint32_t type, std::uint32_t index) const
{
    const auto found = m_sections.find({type, index});
    return found != m_sections.end() ? found->second.m_flags : 0;
}
