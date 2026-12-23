#include "ClusterFile.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Formats/MeshFormat.h>

#include <doctest/doctest.h>

#include <algorithm>

using namespace reality::core;

ClusterFile::ClusterFile(const std::vector<std::byte>& bytes)
{
    AssetFileHeader header;
    REQUIRE(bytes.size() >= sizeof(header));
    std::memcpy(&header, bytes.data(), sizeof(header));
    for (std::uint32_t i = 0; i < header.m_sectionCount; ++i)
    {
        Section section;
        std::memcpy(&section.record, bytes.data() + sizeof(header) + i * sizeof(AssetSectionRecord),
                    sizeof(AssetSectionRecord));
        const auto first = bytes.begin() + static_cast<std::ptrdiff_t>(section.record.m_offset);
        section.data.assign(first, first + static_cast<std::ptrdiff_t>(section.record.m_size));
        m_sections.push_back(std::move(section));
    }
}

const ClusterFile::Section* ClusterFile::Find(MeshSection type) const
{
    const auto found = std::find_if(m_sections.begin(), m_sections.end(), [type](const Section& section) {
        return section.record.m_type == static_cast<std::uint32_t>(type) && section.record.m_index == 0;
    });
    return found != m_sections.end() ? &*found : nullptr;
}

void ClusterFile::SetData(MeshSection type, std::vector<std::byte> data)
{
    const Section* const section = Find(type);
    REQUIRE(section != nullptr);
    m_sections[static_cast<std::size_t>(section - m_sections.data())].data = std::move(data);
}

void ClusterFile::Remove(MeshSection type)
{
    std::erase_if(m_sections, [type](const Section& section) {
        return section.record.m_type == static_cast<std::uint32_t>(type);
    });
}

std::vector<std::byte> ClusterFile::Build() const
{
    AssetContainerWriter writer;
    for (const Section& section : m_sections)
    {
        writer.AddSection(section.record.m_type, section.record.m_index, section.record.m_stride,
                          section.record.m_flags, section.data);
    }
    return writer.Build(MeshFormat::kMagic, MeshFormat::kVersion);
}

AssetReadResult ClusterFile::Open(const std::vector<std::byte>& bytes)
{
    AssetBuffer buffer = AssetBuffer::Allocate(bytes.size());
    REQUIRE(!buffer.IsEmpty());
    std::memcpy(buffer.GetBytes().data(), bytes.data(), bytes.size());
    MeshView view;
    return MeshView::Open(buffer.GetBytes(), view);
}
