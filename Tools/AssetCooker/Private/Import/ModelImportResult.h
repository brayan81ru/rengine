#pragma once

#include <RealityAssetMeta/ModelMaterialSlot.h>

#include <string>
#include <vector>

namespace reality::cooker
{

struct ModelImportResult
{
    std::vector<std::string> writtenFiles{}; // Relative to the source directory, with '/', in the order written.
    std::vector<assetmeta::ModelMaterialSlot> slots{}; // Those of the .rmeta of the model.
};

} // namespace reality::cooker
