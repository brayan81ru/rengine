#pragma once

#include <RealityAssetMeta/CookPlatform.h>

#include <optional>
#include <string_view>

namespace reality::assetmeta
{

// The names of the platforms in the files and in the command line.
//
// Stateless. Threads: safe from any thread.
class CookPlatforms
{
public:
    CookPlatforms() = delete;

    static std::string_view GetName(CookPlatform platform) noexcept;

    // Case sensitive.
    static std::optional<CookPlatform> FindByName(std::string_view name) noexcept;
};

} // namespace reality::assetmeta
