#pragma once

#include <RealityCore/Formats/AssetSectionRecord.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::core
{

// Builds a file with an AssetFileHeader, with the rules of docs/formats/README.md. The other side of AssetContainer.
// The cooker uses it, and so does the engine to save scenes.
//
// The same sections give the same bytes, whatever the order in which they are added.
//
// Ownership: copies what it is given. Threads: no synchronization of its own.
class AssetContainerWriter
{
public:
    // Sections may come in any order; each (type, index) once (asserted). Without data there is no section.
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
        AssetSectionRecord record;
        std::vector<std::byte> data;
    };

    std::vector<Section> m_sections;
};

} // namespace reality::core
