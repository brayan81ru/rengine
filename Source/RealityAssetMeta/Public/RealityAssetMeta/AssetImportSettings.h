#pragma once

#include <RealityAssetMeta/ModelImportSettings.h>

#include <variant>

namespace reality::assetmeta
{

// What the source means: the same in every target, so it has no overrides. monostate: the importer has none.
using AssetImportSettings = std::variant<std::monostate, ModelImportSettings>;

} // namespace reality::assetmeta
