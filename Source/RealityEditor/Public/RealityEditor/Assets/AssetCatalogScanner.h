#pragma once

#include <RealityEditor/Assets/AssetCatalogData.h>
#include <RealityEditor/Assets/AssetCatalogDesc.h>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::editor
{

// Joins the sources, their .rmeta, the index of the cooker and the manifest.
//
// It writes only .rmeta: the default one of a source that has none, and a new identity for a copy made with its .rmeta,
// with a warning. A .rmeta that cannot be read is left as it is.
//
// Blocking: it reads every .rmeta. Stateless. Threads: any one; types is that of assetmeta::AssetMetaTypes, frozen.
class AssetCatalogScanner
{
public:
    AssetCatalogScanner() = delete;

    static AssetCatalogData Scan(const AssetCatalogDesc& desc, const core::TypeRegistry& types);
};

} // namespace reality::editor
