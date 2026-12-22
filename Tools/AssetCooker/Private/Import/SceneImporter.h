#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/SourceFile.h>
#include <Import/ImportedModel.h>

#include <filesystem>
#include <optional>

namespace reality::cooker
{

// Reads a model with Assimp and bakes the transforms of its nodes. Missing normals are flat, as glTF
// asks. Skins, morph targets, cameras and lights are not cooked.
class SceneImporter
{
public:
    // sourceRoot: canonical. Empty result, with the reason in the report, if the model is not usable.
    static std::optional<ImportedModel> Import(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                               const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
