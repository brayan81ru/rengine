#pragma once

#include <RealityCore/Formats/AssetSectionRecord.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::cooker
{

// Builds the container that .rmesh, .rmat and the manifest share. See core::AssetFileHeader.
class AssetContainerWriter
{
public:
    // Sections may come in any order; each (type, index) once. Without elements there is no section.
    void AddSection(std::uint32_t type, std::uint32_t index, std::uint32_t stride, std::uint32_t flags,
                    std::span<const std::byte> data);

    // An array of one of the types of RealityCore/Formats.
    template <class T>
    void AddArray(std::uint32_t type, std::uint32_t index, std::uint32_t flags, const std::vector<T>& elements)
    {
        AddSection(type, index, static_cast<std::uint32_t>(sizeof(T)), flags, std::as_bytes(std::span(elements)));
    }

    std::vector<std::byte> Build(std::uint32_t magic, std::uint16_t version) const;

private:
    struct Section
    {
        core::AssetSectionRecord record;
        std::vector<std::byte> data;
    };

    std::vector<Section> m_sections;
};

} // namespace reality::cooker
