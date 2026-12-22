#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Output/CookedAsset.h>

#include <filesystem>
#include <optional>
#include <string>

namespace reality::cooker
{

// Passes a .rscene or a .rprefab, which the engine saves already in its final format, to the output as it is, at the
// same path. It checks the container with core::SceneFileView and tells the manifest its dependencies.
//
// It does not look inside of the archive, whose types are of the engine and of the game. Cooker checks afterwards that
// every dependency is an asset of the run: an error, because that scene could not be loaded.
class SceneFileCooker
{
public:
    // relativePath: as in ScanResult. Empty result, with the reason in the report, if the file is not valid.
    static std::optional<CookedAsset> Cook(const std::filesystem::path& sourceRoot, const std::string& relativePath,
                                           const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
