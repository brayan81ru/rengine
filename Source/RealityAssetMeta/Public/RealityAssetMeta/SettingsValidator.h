#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/AssetImportSettings.h>

#include <string>
#include <vector>

namespace reality::assetmeta
{

// The rules that the comments of the settings give: ranges, finite numbers, the syntax of the characters of a font, keys of
// slots without repeating. The reader of the files, the cooker and the editor share them.
//
// Stateless. Threads: safe from any thread.
class SettingsValidator
{
public:
    SettingsValidator() = delete;

    // One message for each problem, in English, with the path of the setting first. Empty: valid.
    static std::vector<std::string> Validate(const AssetImportSettings& settings);
    static std::vector<std::string> Validate(const AssetCookSettings& settings);
};

} // namespace reality::assetmeta
