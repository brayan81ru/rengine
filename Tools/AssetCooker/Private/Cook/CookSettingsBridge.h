#pragma once

#include <Cook/CookSettings.h>

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/AssetImporterKind.h>

namespace reality::cooker
{

// Between the settings of the run, which the sys.Cooker.* CVars give, and those of one asset.
//
// Stateless.
class CookSettingsBridge
{
public:
    CookSettingsBridge() = delete;

    // The layer of the defaults: what the run says of the importer. monostate for one without cooking settings.
    static assetmeta::AssetCookSettings FromRun(assetmeta::AssetImporterKind kind, const CookSettings& run);

    // Replaces in the settings of the run those that the asset has. The limits of the run stay.
    static void Apply(const assetmeta::AssetCookSettings& asset, CookSettings& target);
};

} // namespace reality::cooker
