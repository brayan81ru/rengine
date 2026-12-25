#pragma once

#include <RealityEditor/Assets/AssetCatalogDesc.h>

#include <string>
#include <string_view>

namespace reality::editor
{

// The assets that are made in the browser: folders, materials and instances, each file with its .rmeta. It never replaces
// a file. They are cooked with the next cooking.
//
// Every function returns the reason why it could not, for the user; empty on success.
//
// Stateless. Threads: the Game Thread.
class AssetAuthoring
{
public:
    AssetAuthoring() = delete;

    // folder: where, as AssetCatalogEntry::m_folder. name: of the new one, without extension.
    static std::string CreateFolder(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name);
    static std::string CreateMaterial(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name);
    // parent: AssetCatalogEntry::m_cookedPath of a material.
    // A .rmatgraph with what assetmeta::MaterialGraphEdits::MakeDefault gives.
    static std::string CreateMaterialGraph(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name);

    static std::string CreateMaterialInstance(const AssetCatalogDesc& desc, std::string_view folder,
                                              std::string_view name, std::string_view parent);
};

} // namespace reality::editor
