#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>

#include <cstddef>
#include <string>
#include <vector>

namespace reality::cooker
{

// A file to write, with what the manifest says about it.
struct CookedAsset
{
    std::string path; // Logical path.
    core::AssetType type = core::AssetType::Unknown;
    std::vector<std::byte> bytes;
    std::vector<core::AssetId> dependencies; // Direct, strictly increasing.
};

} // namespace reality::cooker
