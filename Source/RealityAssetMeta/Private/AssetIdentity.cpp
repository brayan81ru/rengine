#include <RealityAssetMeta/AssetIdentity.h>

#include <RealityCore/Assets/AssetPath.h>

namespace reality::assetmeta
{

bool AssetIdentity::IsValid(std::string_view identity) noexcept
{
    return core::AssetPath::IsValid(identity);
}

std::string AssetIdentity::FromSourcePath(std::string_view sourcePath)
{
    const std::size_t dot = sourcePath.find_last_of('.');
    const std::size_t slash = sourcePath.find_last_of('/');
    const bool hasExtension =
        dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash + 1) && dot > 0;
    return std::string(hasExtension ? sourcePath.substr(0, dot) : sourcePath);
}

} // namespace reality::assetmeta
