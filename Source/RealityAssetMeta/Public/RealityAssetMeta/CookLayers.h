#pragma once

#include <RealityAssetMeta/CookPlatform.h>
#include <RealityAssetMeta/CookSettingsPatch.h>

#include <functional>
#include <map>
#include <string>

namespace reality::assetmeta
{

// What an asset, or the project for an importer, says of the cooking. The later one wins: base, platform, profile.
// All the patches are of the same importer.
struct CookLayers
{
    CookSettingsPatch m_base{AssetImporterKind::Material}; // Material: the importer without settings.
    std::map<CookPlatform, CookSettingsPatch> m_platforms{}; // Without empty patches.
    std::map<std::string, CookSettingsPatch, std::less<>> m_profiles{}; // By CookProfile::m_name. Without empty patches.

    friend bool operator==(const CookLayers&, const CookLayers&) = default;
};

} // namespace reality::assetmeta
