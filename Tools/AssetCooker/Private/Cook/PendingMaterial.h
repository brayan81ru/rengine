#pragma once

#include <Material/BoundTexture.h>

#include <RealityAssetMeta/Material/MaterialDescription.h>

#include <string>
#include <vector>

namespace reality::cooker
{

// A material that is written once every texture has its path.
struct PendingMaterial
{
    std::string path{}; // Logical path of its .rmat.
    assetmeta::MaterialDescription material{}; // Without textures: those are below.
    std::vector<BoundTexture> textures{};
    std::string source{}; // The source file that gives it.
};

} // namespace reality::cooker
