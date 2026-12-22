#pragma once

#include <Material/ImportedTexture.h>

#include <RealityCore/Formats/MaterialBlendMode.h>

#include <cstddef>
#include <string>
#include <vector>

namespace reality::cooker
{

// Values of a Core_PBR material. The defaults are those of glTF 2.0.
struct ImportedMaterial
{
    std::string name; // As in the source. Valid UTF-8, may be empty.
    std::size_t sourceIndex = 0;
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque;
    bool twoSided = false;
    float alphaCutoff = 0.5f;
    float baseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float metallic = 1.0f;
    float roughness = 1.0f;
    float normalScale = 1.0f;
    float occlusionStrength = 1.0f;
    float emissive[3] = {0.0f, 0.0f, 0.0f};
    std::vector<ImportedTexture> textures; // At most one per slot.
};

} // namespace reality::cooker
