#include <RealityEditor/Assets/AssetContents.h>

#include <algorithm>
#include <string_view>

namespace reality::editor
{

std::vector<const AssetCatalogEntry*> AssetContents::Find(const AssetCatalogData& data,
                                                          std::span<const std::string> paths)
{
    const auto isUnder = [](std::string_view path, std::string_view of) {
        return path == of || (path.size() > of.size() && path.starts_with(of) && path[of.size()] == '/');
    };
    std::vector<const AssetCatalogEntry*> found;
    for (const AssetCatalogEntry& entry : data.m_entries)
    {
        if (!entry.m_file.empty()
            && std::ranges::any_of(paths, [&](const std::string& path) { return isUnder(entry.m_path, path); }))
        {
            found.push_back(&entry);
        }
    }
    const std::size_t sources = found.size();
    for (const AssetCatalogEntry& entry : data.m_entries)
    {
        if (!entry.m_file.empty())
        {
            continue;
        }
        const std::string_view cooked = entry.m_cookedPath;
        for (std::size_t i = 0; i < sources; ++i)
        {
            const AssetCatalogEntry& source = *found[i];
            const std::string_view identity =
                std::string_view(source.m_cookedPath).substr(0, source.m_cookedPath.rfind('.'));
            if (!cooked.starts_with(identity))
            {
                continue;
            }
            const std::string_view rest = cooked.substr(identity.size());
            const bool isInside = (source.m_type == core::AssetType::Mesh || source.m_type == core::AssetType::Font)
                && rest.starts_with('/');
            const bool isVariant = source.m_type == core::AssetType::Texture
                && (rest == "_normal.dds" || rest == "_linear.dds");
            if (isInside || isVariant)
            {
                found.push_back(&entry);
                break;
            }
        }
    }
    return found;
}

} // namespace reality::editor
