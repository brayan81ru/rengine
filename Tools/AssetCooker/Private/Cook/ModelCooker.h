#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/CookedModel.h>
#include <Cook/SourceFile.h>
#include <Import/ImportFile.h>
#include <Texture/TextureLibrary.h>

#include <filesystem>
#include <optional>

namespace reality::cooker
{

// Cooks one model in memory: its mesh, and its materials up to the paths of their textures. An imported model, one
// with a .rimport, has no materials of its own: its slots take those that the file names.
class ModelCooker
{
public:
    // Empty result, with the reason in the report, if the model cannot be cooked.
    static std::optional<CookedModel> Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                           const CookSettings& settings, const ImportFile* importFile,
                                           TextureLibrary& textures, CookReport& report);
};

} // namespace reality::cooker
