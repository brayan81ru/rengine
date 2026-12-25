#pragma once

#include <RealityAssetMeta/AssetMeta.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::assetmeta
{

// The text of a .rmeta. It does not touch the disk: whoever calls reads with a limit of size, and writes with
// core::FileSystem::WriteText, which is atomic.
//
// Only the cooker and the editor link this module: a game never has these files.
//
// Stateless. types: the registry of AssetMetaTypes, frozen. Threads: safe from any thread.
class AssetMetaFile
{
public:
    AssetMetaFile() = delete;

    static constexpr std::string_view kExtension = ".rmeta"; // After the whole name: "Crate.glb.rmeta".
    static constexpr std::uint32_t kVersion = 1; // Of the structure of the file.

    // The one of a source without file: identity of its path and nothing changed. Empty: not a source of an asset.
    static std::optional<AssetMeta> MakeDefault(std::string_view sourcePath);

    // The text is untrusted. sourcePath: of its source, whose extension must be of the importer. An older importerVersion
    // is converted; a newer one is an error. Empty, with the reasons added to errors, if it is not valid.
    static std::optional<AssetMeta> Read(const core::TypeRegistry& types, std::string_view sourcePath,
                                         std::string_view text, std::vector<std::string>& errors);

    // Always the same text for the same content: order of the reflection, four spaces, LF, UTF-8 without BOM. Reading it
    // gives an equal AssetMeta. Import settings with their default value are left out; the ones of a patch, never.
    static std::string Write(const core::TypeRegistry& types, const AssetMeta& meta);
};

} // namespace reality::assetmeta
