#pragma once

#include <RealityEditor/Assets/AssetCatalogData.h>

#include <span>
#include <string>
#include <vector>

namespace reality::editor
{

// What goes with some sources and folders: the assets of the files that they are or have, and what those sources give,
// such as the materials of a model or the variants of a texture.
//
// Stateless. Threads: any.
class AssetContents
{
public:
    AssetContents() = delete;

    // The pointers are into data.
    static std::vector<const AssetCatalogEntry*> Find(const AssetCatalogData& data, std::span<const std::string> paths);
};

} // namespace reality::editor
