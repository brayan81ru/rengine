#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>

#include <cstdint>
#include <span>
#include <string_view>

namespace reality::core
{

// What an IAssetSource knows of an asset without reading it. The path and the dependencies belong to the source.
struct AssetInfo
{
    AssetType m_type = AssetType::Unknown; // It may be a value unknown to this build.
    std::uint64_t m_fileSize = 0; // Bytes of the cooked file, once read. Not zero.
    std::string_view m_path; // Logical path, for messages. A source may not have it: empty.
    std::span<const AssetId> m_dependencies; // The direct ones: materials of a mesh, textures of a material.
};

} // namespace reality::core
