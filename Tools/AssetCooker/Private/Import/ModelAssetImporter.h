#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Import/ModelImportResult.h>

#include <filesystem>
#include <optional>
#include <string_view>

namespace reality::cooker
{

// Turns the materials and textures of a model into assets of their own, next to it, for the command line and the
// editor. "Props/Crate.glb" gets "Props/Crate/Materials/*.rmaterial", "Props/Crate/Textures/*" with its embedded
// images, their .rmeta, and the slots in "Props/Crate.glb.rmeta". The new assets have as identity the path that they had
// inside the model. See docs/formats/rmeta.md.
//
// Importing again only adds: the materials of new slots and their entries. It changes no other file that exists.
class ModelAssetImporter
{
public:
    // modelPath: of a .glb or .obj, relative to sourceDirectory, with its exact case. Empty result, with the reasons
    // in the report and nothing written (unless writing itself fails), if it cannot be imported.
    static std::optional<ModelImportResult> Import(const std::filesystem::path& sourceDirectory,
                                                   std::string_view modelPath, const CookSettings& settings,
                                                   CookReport& report);
};

} // namespace reality::cooker
