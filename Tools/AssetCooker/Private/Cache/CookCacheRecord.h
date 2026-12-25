#pragma once

#include <Cache/CookInput.h>

#include <RealityCore/Formats/AssetType.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reality::cooker
{

// Everything that decides the bytes of a cooked asset. Two equal records give the same bytes, on any machine.
//
// The target is not here, only what it resolved to: two profiles that agree on an asset share its result.
struct CookCacheRecord
{
    std::string path{}; // Logical path of the output.
    core::AssetType type = core::AssetType::Unknown;
    std::uint32_t formatVersion = 0; // Of the container of the output. 0 in a .dds.
    std::uint32_t cookVersion = 0; // Of the code that makes this type: increased by whoever changes its output.
    std::vector<CookInput> inputs{}; // By path.

    // core::ArchiveSerializer of the resolved cooking settings, and of the import settings when they count.
    std::vector<std::byte> settings{};

    // What other assets ask of this one, such as the use and the channels of a texture, or the paths that the slots of a model
    // resolve to. Text, with a format of each type.
    std::string context{};

    friend bool operator==(const CookCacheRecord&, const CookCacheRecord&) = default;
};

} // namespace reality::cooker
