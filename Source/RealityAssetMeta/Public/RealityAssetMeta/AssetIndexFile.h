#pragma once

#include <RealityAssetMeta/AssetIndexEntry.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// The text that the cooker leaves for the catalog of the editor: which source gives each cooked asset. It is written with
// --index, out of the directory of the cooked assets (the cooker checks it), so it is never deployed.
//
// Stateless. Threads: safe from any thread.
class AssetIndexFile
{
public:
    AssetIndexFile() = delete;

    static constexpr std::uint32_t kVersion = 1;

    // The text is untrusted. Another version is an error: it is generated again by cooking.
    static std::optional<std::vector<AssetIndexEntry>> Read(std::string_view text, std::vector<std::string>& errors);

    // By source path, in order of bytes.
    static std::string Write(std::span<const AssetIndexEntry> entries);
};

} // namespace reality::assetmeta
