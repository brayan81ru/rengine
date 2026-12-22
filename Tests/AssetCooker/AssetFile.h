#pragma once

#include <RealityCore/Formats/AssetSectionRecord.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Test-side reader of the container of .rmesh, .rmat and .rmanifest files. It applies the checks of
// docs/formats/README.md on its own, without using the code of the cooker.
class AssetFile
{
public:
    // Empty GetError means that the file passed every check of the container.
    AssetFile(std::vector<std::byte> bytes, std::uint32_t magic, std::uint16_t version);

    const std::string& GetError() const { return m_error; }

    bool Has(std::uint32_t type, std::uint32_t index = 0) const;
    std::uint32_t GetFlags(std::uint32_t type, std::uint32_t index = 0) const;

    // Elements of a section; empty if it is not there or its stride is not that of T.
    template <class T>
    std::vector<T> Read(std::uint32_t type, std::uint32_t index = 0) const
    {
        const auto found = m_sections.find({type, index});
        if (found == m_sections.end() || found->second.m_stride != sizeof(T))
        {
            return {};
        }
        std::vector<T> elements(static_cast<std::size_t>(found->second.m_size) / sizeof(T));
        std::memcpy(elements.data(), m_bytes.data() + found->second.m_offset, elements.size() * sizeof(T));
        return elements;
    }

private:
    std::vector<std::byte> m_bytes;
    std::map<std::pair<std::uint32_t, std::uint32_t>, reality::core::AssetSectionRecord> m_sections;
    std::string m_error;
};
