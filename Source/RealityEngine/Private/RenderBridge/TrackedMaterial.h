#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <vector>

namespace reality::engine
{

// What is kept of a material: its textures, known once its file is loaded.
struct TrackedMaterial
{
    std::vector<core::AssetId> textures;
    bool areTexturesRequested = false;
};

} // namespace reality::engine
