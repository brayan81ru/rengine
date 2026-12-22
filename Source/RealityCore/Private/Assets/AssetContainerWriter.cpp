#include <RealityCore/Assets/AssetContainerWriter.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace reality::core
{

namespace
{

std::uint64_t Align(std::uint64_t offset) noexcept
{
    constexpr std::uint64_t kAlignment = AssetFileHeader::kSectionAlignment;
    return (offset + kAlignment - 1) / kAlignment * kAlignment;
}

} // namespace

void AssetContainerWriter::AddSection(std::uint32_t type, std::uint32_t index, std::uint32_t stride,
                                      std::uint32_t flags, std::span<const std::byte> data)
{
    if (data.empty())
    {
        return;
    }
    for (const Section& existing : m_sections)
    {
        REALITY_ASSERT(existing.record.m_type != type || existing.record.m_index != index);
    }
    Section section;
    section.record.m_type = type;
    section.record.m_index = index;
    section.record.m_stride = stride;
    section.record.m_flags = flags;
    section.record.m_size = data.size();
    section.record.m_hash = Fnv1a64::Hash(data);
    section.data.assign(data.begin(), data.end());
    m_sections.push_back(std::move(section));
}

std::vector<std::byte> AssetContainerWriter::Build(std::uint32_t magic, std::uint16_t version) const
{
    std::vector<const Section*> sorted;
    for (const Section& section : m_sections)
    {
        sorted.push_back(&section);
    }
    std::sort(sorted.begin(), sorted.end(), [](const Section* a, const Section* b) {
        return a->record.m_type != b->record.m_type ? a->record.m_type < b->record.m_type
                                                    : a->record.m_index < b->record.m_index;
    });

    std::vector<AssetSectionRecord> table;
    std::uint64_t end = sizeof(AssetFileHeader) + sorted.size() * sizeof(AssetSectionRecord);
    for (const Section* section : sorted)
    {
        AssetSectionRecord record = section->record;
        record.m_offset = Align(end);
        end = record.m_offset + record.m_size;
        table.push_back(record);
    }

    AssetFileHeader header;
    header.m_magic = magic;
    header.m_formatVersion = version;
    header.m_fileSize = end;
    header.m_sectionCount = static_cast<std::uint32_t>(table.size());
    header.m_tableHash = Fnv1a64::Hash(std::as_bytes(std::span(table)));

    std::vector<std::byte> file(static_cast<std::size_t>(end)); // Padding stays zero.
    std::memcpy(file.data(), &header, sizeof(header));
    std::memcpy(file.data() + sizeof(header), table.data(), table.size() * sizeof(AssetSectionRecord));
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        std::memcpy(file.data() + table[i].m_offset, sorted[i]->data.data(), sorted[i]->data.size());
    }
    return file;
}

} // namespace reality::core
