#include <Output/ManifestWriter.h>


#include <RealityAssetMeta/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/ManifestEntry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <cstdint>
#include <span>

namespace reality::cooker
{

std::vector<std::byte> ManifestWriter::Write(const std::vector<CookedAsset>& assets)
{
    std::vector<const CookedAsset*> sorted;
    assetmeta::StringTable strings;
    for (const CookedAsset& asset : assets)
    {
        sorted.push_back(&asset);
        strings.Add(asset.path);
    }
    std::sort(sorted.begin(), sorted.end(), [](const CookedAsset* a, const CookedAsset* b) {
        return core::AssetId::FromPath(a->path) < core::AssetId::FromPath(b->path);
    });
    const std::vector<std::byte> stringBytes = strings.Build();

    std::vector<core::ManifestEntry> entries;
    std::vector<core::AssetId> dependencies;
    for (const CookedAsset* asset : sorted)
    {
        core::ManifestEntry entry;
        entry.m_id = core::AssetId::FromPath(asset->path);
        entry.m_fileSize = asset->bytes.size();
        entry.m_contentHash = core::Fnv1a64::Hash(std::span<const std::byte>(asset->bytes));
        entry.m_path = strings.Find(asset->path);
        entry.m_type = asset->type;
        entry.m_firstDependency = static_cast<std::uint32_t>(dependencies.size());
        entry.m_dependencyCount = static_cast<std::uint32_t>(asset->dependencies.size());
        dependencies.insert(dependencies.end(), asset->dependencies.begin(), asset->dependencies.end());
        entries.push_back(entry);
    }

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter container;
    container.AddArray(static_cast<std::uint32_t>(core::ManifestSection::Entries), 0, kRequired, entries);
    container.AddArray(static_cast<std::uint32_t>(core::ManifestSection::Dependencies), 0, kRequired, dependencies);
    container.AddArray(static_cast<std::uint32_t>(core::ManifestSection::Strings), 0, kRequired, stringBytes);
    return container.Build(core::ManifestFormat::kMagic, core::ManifestFormat::kVersion);
}

} // namespace reality::cooker
