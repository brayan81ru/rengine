#pragma once

#include <RealityAssetMeta/AssetImportSettings.h>
#include <RealityAssetMeta/AssetImporterKind.h>
#include <RealityAssetMeta/CookLayers.h>

#include <string>

namespace reality::assetmeta
{

// The content of a .rmeta: who the asset is, how its source is understood and how it is cooked. See docs/formats/rmeta.md.
//
// A value type; the settings are those of m_importer.
struct AssetMeta
{
    AssetImporterKind m_importer = AssetImporterKind::Material;

    // Where the asset was when it was created, without extension: "Props/Crate". It never changes. The cooked files are
    // named after it, and their hash is the core::AssetId, so moving the source changes nothing. See AssetIdentity.
    std::string m_identity{};

    AssetImportSettings m_import{};
    CookLayers m_cook{};

    friend bool operator==(const AssetMeta&, const AssetMeta&) = default;
};

} // namespace reality::assetmeta
