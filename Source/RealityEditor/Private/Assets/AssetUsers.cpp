#include <RealityEditor/Assets/AssetUsers.h>

#include <RealityCore/Assets/LooseAssetSource.h>

#include <algorithm>
#include <unordered_set>

namespace reality::editor
{

bool AssetUsers::Read(const std::filesystem::path& cookedDirectory, std::string& error)
{
    m_users.clear();
    core::AssetLoadError loadError = core::AssetLoadError::None;
    const auto source = cookedDirectory.empty() ? nullptr : core::LooseAssetSource::Open(cookedDirectory, loadError);
    if (!source)
    {
        error = "The cooked assets cannot be read.";
        return false;
    }
    const core::ManifestView& view = source->GetManifest();
    for (const core::ManifestEntry& entry : view.GetEntries())
    {
        const core::AssetId user = core::AssetId::FromPath(view.GetPath(entry));
        for (const core::AssetId dependency : view.GetDependencies(entry))
        {
            m_users[dependency.m_value].push_back(user);
        }
    }
    return true;
}

std::vector<core::AssetId> AssetUsers::Find(std::span<const core::AssetId> assets) const
{
    std::unordered_set<std::uint64_t> own;
    for (const core::AssetId asset : assets)
    {
        own.insert(asset.m_value);
    }
    std::vector<core::AssetId> found;
    for (const core::AssetId asset : assets)
    {
        const auto users = m_users.find(asset.m_value);
        if (users == m_users.end())
        {
            continue;
        }
        for (const core::AssetId user : users->second)
        {
            if (!own.contains(user.m_value))
            {
                found.push_back(user);
            }
        }
    }
    std::ranges::sort(found);
    const auto repeated = std::ranges::unique(found);
    found.erase(repeated.begin(), repeated.end());
    return found;
}

} // namespace reality::editor
