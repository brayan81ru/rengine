#pragma once

#include <string>
#include <string_view>

namespace reality::assetmeta
{

// The permanent name of an asset: a logical path without extension. The cooked files are identity + suffix ("Props/Crate" +
// ".rmesh", + "/Planks.rmat"), so core::AssetId, the manifest and the packages stay as they are, and an asset that was
// never moved keeps the id that it had before the .rmeta existed.
//
// Stateless. Threads: safe from any thread.
class AssetIdentity
{
public:
    AssetIdentity() = delete;

    // The rules of core::AssetPath.
    static bool IsValid(std::string_view identity) noexcept;

    // The path without its extension. Of a source without .rmeta, and the first choice for a new one.
    static std::string FromSourcePath(std::string_view sourcePath);
};

} // namespace reality::assetmeta
