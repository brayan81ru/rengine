#pragma once

#include <RealityAssetMeta/ModelMaterialMode.h>
#include <RealityAssetMeta/ModelMaterialSlot.h>

#include <vector>

namespace reality::assetmeta
{

// What a model is, the same for every platform and profile. It replaces the .rimport.
struct ModelImportSettings
{
    ModelMaterialMode m_materialMode = ModelMaterialMode::Embedded;
    std::vector<ModelMaterialSlot> m_materials{}; // Only with External. In the order of the file, without repeated keys.

    friend bool operator==(const ModelImportSettings&, const ModelImportSettings&) = default;
};

} // namespace reality::assetmeta
