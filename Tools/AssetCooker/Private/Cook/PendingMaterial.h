#pragma once

#include <Material/BoundTexture.h>

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>

#include <memory>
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
    // Of the master of a material graph, both or none: its shader, with the metadata, for its instances, and the program
    // that goes inside of its .rmat.
    std::shared_ptr<const core::MaterialShaderDesc> shader{};
    std::shared_ptr<const core::GeneratedMaterialShader> program{};
};

} // namespace reality::cooker
