#include "AssetImage.h"

#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstring>
#include <tuple>
#include <utility>

using reality::core::AssetBuffer;
using reality::core::AssetFileHeader;
using reality::core::AssetSectionRecord;
using reality::core::Fnv1a64;

namespace
{

constexpr std::size_t kHeaderBytes = sizeof(AssetFileHeader);
constexpr std::size_t kRecordBytes = sizeof(AssetSectionRecord);

void RehashTable(std::vector<std::byte>& file)
{
    AssetFileHeader header;
    std::memcpy(&header, file.data(), kHeaderBytes);
    const std::size_t tableBytes = header.m_sectionCount * kRecordBytes;
    if (tableBytes <= file.size() - kHeaderBytes)
    {
        header.m_tableHash = Fnv1a64::Hash(std::span<const std::byte>(file).subspan(kHeaderBytes, tableBytes));
        std::memcpy(file.data(), &header, kHeaderBytes);
    }
}

} // namespace

void AssetImage::Set(std::uint32_t type, std::uint32_t index, std::uint32_t stride, std::span<const std::byte> data,
                     std::uint32_t flags)
{
    Remove(type, index);
    Section section;
    section.record.m_type = type;
    section.record.m_index = index;
    section.record.m_stride = stride;
    section.record.m_flags = flags;
    section.data.assign(data.begin(), data.end());
    const auto position = std::find_if(m_sections.begin(), m_sections.end(), [type, index](const Section& other) {
        return std::tie(other.record.m_type, other.record.m_index) > std::tie(type, index);
    });
    m_sections.insert(position, std::move(section));
}

void AssetImage::Remove(std::uint32_t type, std::uint32_t index)
{
    std::erase_if(m_sections, [type, index](const Section& section) {
        return section.record.m_type == type && section.record.m_index == index;
    });
}

std::vector<std::byte> AssetImage::Build(std::uint32_t magic, std::uint16_t version) const
{
    std::vector<AssetSectionRecord> table;
    std::size_t end = kHeaderBytes + m_sections.size() * kRecordBytes;
    for (const Section& section : m_sections)
    {
        AssetSectionRecord record = section.record;
        record.m_offset = (end + 15) / 16 * 16;
        record.m_size = section.data.size();
        record.m_hash = Fnv1a64::Hash(std::span<const std::byte>(section.data));
        end = static_cast<std::size_t>(record.m_offset) + section.data.size();
        table.push_back(record);
    }

    AssetFileHeader header;
    header.m_magic = magic;
    header.m_formatVersion = version;
    header.m_fileSize = end;
    header.m_sectionCount = static_cast<std::uint32_t>(table.size());
    header.m_tableHash = Fnv1a64::Hash(std::as_bytes(std::span(table)));

    std::vector<std::byte> file(end);
    std::memcpy(file.data(), &header, kHeaderBytes);
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        std::memcpy(file.data() + kHeaderBytes + i * kRecordBytes, &table[i], kRecordBytes);
        std::copy(m_sections[i].data.begin(), m_sections[i].data.end(),
                  file.begin() + static_cast<std::ptrdiff_t>(table[i].m_offset));
    }
    return file;
}

AssetBuffer AssetImage::ToBuffer(std::span<const std::byte> bytes)
{
    AssetBuffer buffer = AssetBuffer::Allocate(bytes.size());
    if (!buffer.IsEmpty())
    {
        std::memcpy(buffer.GetBytes().data(), bytes.data(), bytes.size());
    }
    return buffer;
}

void AssetImage::Rehash(std::vector<std::byte>& file)
{
    if (file.size() < kHeaderBytes)
    {
        return;
    }
    AssetFileHeader header;
    std::memcpy(&header, file.data(), kHeaderBytes);
    if (header.m_sectionCount > (file.size() - kHeaderBytes) / kRecordBytes)
    {
        return;
    }
    for (std::size_t i = 0; i < header.m_sectionCount; ++i)
    {
        AssetSectionRecord record = GetRecord(file, i);
        if (record.m_offset <= file.size() && record.m_size <= file.size() - record.m_offset)
        {
            record.m_hash = Fnv1a64::Hash(std::span<const std::byte>(file).subspan(
                static_cast<std::size_t>(record.m_offset), static_cast<std::size_t>(record.m_size)));
            std::memcpy(file.data() + kHeaderBytes + i * kRecordBytes, &record, kRecordBytes);
        }
    }
    RehashTable(file);
}

AssetSectionRecord AssetImage::GetRecord(const std::vector<std::byte>& file, std::size_t i)
{
    AssetSectionRecord record;
    std::memcpy(&record, file.data() + kHeaderBytes + i * kRecordBytes, kRecordBytes);
    return record;
}

void AssetImage::SetRecord(std::vector<std::byte>& file, std::size_t i, const AssetSectionRecord& record)
{
    std::memcpy(file.data() + kHeaderBytes + i * kRecordBytes, &record, kRecordBytes);
    RehashTable(file);
}
