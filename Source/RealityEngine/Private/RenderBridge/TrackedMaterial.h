#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/AssetId.h>

#include <vector>

namespace reality::engine
{

// What is kept of a material, known once its file is loaded: what it needs to be loaded before it, and for as long.
struct TrackedMaterial
{
    std::vector<core::AssetId> textures{}; // Its own, without those of its master.
    // What was announced, to announce it again when what it depends on is replaced.
    core::AssetHandle<core::MaterialView> file{};
    core::AssetId master{}; // Zero if it is a master, or if it failed.
    bool isInstance = false; // Also if it failed.
    bool areDependenciesRequested = false; // The file has been read.
    bool isReplaced = false; // Only within AssetReplacement: released and announced again in this frame.
};

} // namespace reality::engine
