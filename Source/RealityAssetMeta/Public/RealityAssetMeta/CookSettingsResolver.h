#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/AssetImporterKind.h>
#include <RealityAssetMeta/CookSettingsLayer.h>

#include <string_view>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::assetmeta
{

struct CookLayers;
struct CookPolicy;
struct CookTarget;

// Joins the layers of CookSettingsLayer. The cooker and the inspector use the same, so that what the editor shows is what is
// cooked. Everything after it sees only the result, never the layers.
//
// Stateless. types: the registry of AssetMetaTypes, frozen. Threads: safe from any thread.
class CookSettingsResolver
{
public:
    CookSettingsResolver() = delete;

    // defaults: of the importer (asserted). asset: nullptr for an asset without .rmeta.
    // last: the strongest layer that counts, for the value that an override would hide.
    static AssetCookSettings Resolve(const core::TypeRegistry& types, AssetImporterKind kind,
                                     const AssetCookSettings& defaults, const CookPolicy& policy, const CookLayers* asset,
                                     const CookTarget& target, CookSettingsLayer last = CookSettingsLayer::AssetProfile);

    // The layer that gives the value of a setting, to tell the user where it comes from.
    static CookSettingsLayer FindLayer(AssetImporterKind kind, const CookPolicy& policy, const CookLayers* asset,
                                       const CookTarget& target, std::string_view path);
};

} // namespace reality::assetmeta
