#pragma once

#include <Cook/PendingMaterial.h>
#include <Output/CookedAsset.h>
#include <Texture/TextureLibrary.h>

namespace reality::cooker
{

// The .rmat of a material, once every material of its library has asked for its textures and they have their paths.
//
// Stateless.
class MaterialAssetBuilder
{
public:
    MaterialAssetBuilder() = delete;

    static CookedAsset Build(const PendingMaterial& pending, const TextureLibrary& textures);
};

} // namespace reality::cooker
