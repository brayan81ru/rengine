#pragma once

#include <RealityAssetMeta/FontCookSettings.h>
#include <RealityAssetMeta/ModelCookSettings.h>
#include <RealityAssetMeta/TextureCookSettings.h>

#include <variant>

namespace reality::assetmeta
{

// How the asset is written, which a platform or a profile may change. monostate: the importer has none.
using AssetCookSettings = std::variant<std::monostate, TextureCookSettings, ModelCookSettings, FontCookSettings>;

} // namespace reality::assetmeta
