#pragma once

#include <RealityAssetMeta/AssetImporterKind.h>

#include <string>
#include <vector>

namespace reality::assetmeta
{

// A source and what it gave in the last cooking.
struct AssetIndexEntry
{
    std::string m_sourcePath{}; // Where it is now, relative to the root of the sources.
    AssetImporterKind m_importer = AssetImporterKind::Model;

    // Logical paths of its cooked assets, which are identity paths, the main one first. core::AssetId::FromPath gives the ids,
    // and the manifest the types.
    std::vector<std::string> m_outputs{};

    friend bool operator==(const AssetIndexEntry&, const AssetIndexEntry&) = default;
};

} // namespace reality::assetmeta
