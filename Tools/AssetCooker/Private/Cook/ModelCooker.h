#pragma once

#include <Cache/CookCache.h>
#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/CookedModel.h>
#include <Cook/SourceFile.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/ModelImportSettings.h>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reality::cooker
{

// Cooks one model in memory: its mesh, and its materials up to the paths of their textures. An imported model, one whose
// import settings have external materials, has no materials of its own: its slots take those that they name.
class ModelCooker
{
public:
    // identity: of the model, which names what it gives. external: nullptr for a model with embedded materials.
    // settingsKey: its cooking settings as bytes, for the cache. The mesh of a result of the cache is not built again.
    // Empty result, with the reason in the report, if the model cannot be cooked.
    static std::optional<CookedModel> Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                           const std::string& identity, const CookSettings& settings,
                                           const assetmeta::ModelImportSettings* external,
                                           std::vector<std::byte> settingsKey, const CookCache& cache,
                                           TextureLibrary& textures, CookReport& report);
};

} // namespace reality::cooker
