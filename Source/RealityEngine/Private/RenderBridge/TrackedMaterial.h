#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <vector>

namespace reality::engine
{

// What is kept of a material, known once its file is loaded: what it needs to be loaded before it, and for as long.
struct TrackedMaterial
{
    std::vector<core::AssetId> textures; // Its own, without those of its master.
    core::AssetId master; // Zero if it is a master, or if it failed.
    bool isInstance = false; // Also if it failed.
    bool areDependenciesRequested = false; // The file has been read.
};

} // namespace reality::engine
