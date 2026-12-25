#pragma once

#include <RealityAssetMeta/AssetImporterKind.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace reality::assetmeta
{

// The table of the importers: the only place that relates extensions, names and versions.
//
// Stateless. Threads: safe from any thread.
class AssetImporterKinds
{
public:
    AssetImporterKinds() = delete;

    // By the extension, ignoring the case. Empty: not a source of an asset, such as a .mtl or a .rmeta.
    static std::optional<AssetImporterKind> FromSourcePath(std::string_view path) noexcept;

    // The name in the files: "Model", "Texture", "Font", "Material", "Scene" or "Prefab". Case sensitive.
    static std::string_view GetName(AssetImporterKind kind) noexcept;
    static std::optional<AssetImporterKind> FindByName(std::string_view name) noexcept;

    // "importerVersion" of the file: of the meaning of its settings, not of the code that cooks (that is in the key of the
    // cache). Increase it when a setting is renamed or changes its meaning, with its conversion in AssetMetaFile. Adding a
    // setting does not need it.
    static std::uint32_t GetSettingsVersion(AssetImporterKind kind) noexcept;
};

} // namespace reality::assetmeta
