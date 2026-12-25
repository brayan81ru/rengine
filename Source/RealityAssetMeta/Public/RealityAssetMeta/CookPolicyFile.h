#pragma once

#include <RealityAssetMeta/CookPolicy.h>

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

// The text of Assets.rcook, at the root of the sources. Without it, the project has no profiles and changes nothing.
// The same rules as AssetMetaFile.
class CookPolicyFile
{
public:
    CookPolicyFile() = delete;

    static constexpr std::string_view kFileName = "Assets.rcook";
    static constexpr std::uint32_t kVersion = 1;

    static std::optional<CookPolicy> Read(const core::TypeRegistry& types, std::string_view text,
                                          std::vector<std::string>& errors);
    static std::string Write(const core::TypeRegistry& types, const CookPolicy& policy);

    // Whether a CookProfile may have that name, without looking at the others.
    static bool IsValidProfileName(std::string_view name) noexcept;
};

} // namespace reality::assetmeta
