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
// images and "Props/Crate.glb.rimport" with the material of each slot. See docs/formats/rimport.md.
//
// Importing again only adds: the materials of new slots and their entries in the .rimport. No other file that exists
// is written. It is the only thing of the cooker that writes in the source directory.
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
