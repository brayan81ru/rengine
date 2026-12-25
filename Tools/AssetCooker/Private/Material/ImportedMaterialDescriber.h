#pragma once

#include <Material/ImportedMaterial.h>

#include <RealityAssetMeta/Material/MaterialDescription.h>

namespace reality::cooker
{

class ImportedMaterialDescriber
{
public:
    // The material of a model as a master of Core_PBR, with every parameter.
    static assetmeta::MaterialDescription Describe(const ImportedMaterial& material);
};

} // namespace reality::cooker
