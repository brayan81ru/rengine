#include <RealityAssetMeta/CookPlatforms.h>

#include <array>
#include <cstddef>

namespace reality::assetmeta
{

namespace
{

constexpr std::array<std::string_view, 3> kNames{"windows", "linux", "macos"}; // In the order of CookPlatform.

} // namespace

std::string_view CookPlatforms::GetName(CookPlatform platform) noexcept
{
    return kNames[static_cast<std::size_t>(platform)];
}

std::optional<CookPlatform> CookPlatforms::FindByName(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < kNames.size(); ++i)
    {
        if (kNames[i] == name)
        {
            return static_cast<CookPlatform>(i);
        }
    }
    return std::nullopt;
}

} // namespace reality::assetmeta
