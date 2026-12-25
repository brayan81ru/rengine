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
    std::string path{}; // Logical path.
    core::AssetType type = core::AssetType::Unknown;
    std::vector<std::byte> bytes{};
    std::vector<core::AssetId> dependencies{}; // Direct, strictly increasing.
    // A mesh with a slot without material, which shows core::EngineContent::kDefaultMaterial. EngineContentCooker makes it a
    // dependency if it is cooked.
    bool needsDefaultMaterial = false;
    std::string source{}; // Of the source that gave it, relative to the root of the sources, for --index.
    std::vector<std::string> warnings{}; // Of cooking its bytes, which a result of the cache gives again.
};

} // namespace reality::cooker
