#include <RealityEditor/Assets/AssetSourceFinder.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>

namespace reality::editor
{

std::optional<std::pair<std::filesystem::path, std::string>> AssetSourceFinder::Find(const AssetCatalogDesc& desc,
                                                                                     const std::filesystem::path& file)
{
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        const std::filesystem::path relative = file.lexically_relative(root.m_directory);
        if (relative.empty() || *relative.begin() == "..")
        {
            continue;
        }
        if (auto path = core::Paths::ToUtf8(relative))
        {
            std::ranges::replace(*path, '\\', '/');
            return std::pair(root.m_directory, std::move(*path));
        }
    }
    return std::nullopt;
}

} // namespace reality::editor
