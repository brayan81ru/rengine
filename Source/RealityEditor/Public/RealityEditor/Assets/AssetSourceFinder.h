#pragma once

#include <RealityEditor/Assets/AssetCatalogDesc.h>

#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace reality::editor
{

// Where the source of an asset is, as AssetMetaDocument takes it.
//
// Stateless. Threads: any.
class AssetSourceFinder
{
public:
    AssetSourceFinder() = delete;

    // The root of desc that has file, and its path relative to it, with '/'. Empty: none has it.
    static std::optional<std::pair<std::filesystem::path, std::string>> Find(const AssetCatalogDesc& desc,
                                                                             const std::filesystem::path& file);
};

} // namespace reality::editor
