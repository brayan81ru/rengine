#pragma once

#include <Cook/SourceCatalog.h>
#include <Import/PendingFile.h>

#include <RealityAssetMeta/AssetIdentityIndex.h>

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// The .rmeta of the assets that an import creates. Their identity is the path that they had inside the model, so that
// what named them before importing still finds them.
class ImportedAssetMeta
{
public:
    // root and catalog must outlive it.
    ImportedAssetMeta(const std::filesystem::path& root, const SourceCatalog& catalog);

    // For a new source file: the identity wanted or, if it is taken, with "#2"... Adds its .rmeta to files. A .rmeta
    // that was left there without its source is kept, with its identity.
    std::string Add(const std::string& sourcePath, const std::string& wanted, std::vector<PendingFile>& files);

private:
    const std::filesystem::path& m_root;
    const SourceCatalog& m_catalog;
    assetmeta::AssetIdentityIndex m_index; // With the new ones.
};

} // namespace reality::cooker
