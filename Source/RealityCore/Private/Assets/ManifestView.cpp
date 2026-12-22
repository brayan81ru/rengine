#include <RealityCore/Assets/ManifestView.h>

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>

#include <algorithm>
#include <array>

namespace reality::core
{
namespace
{

constexpr std::array kRules{
    AssetSectionRule{static_cast<std::uint32_t>(ManifestSection::Entries), sizeof(ManifestEntry), 1},
    AssetSectionRule{static_cast<std::uint32_t>(ManifestSection::Dependencies), sizeof(AssetId), 1},
    AssetSectionRule{static_cast<std::uint32_t>(ManifestSection::Strings), 1, 1},
};

} // namespace

AssetReadResult ManifestView::Open(std::span<const std::byte> file, ManifestView& view) noexcept
{
    AssetContainer container;
    const AssetReadResult result =
        AssetContainer::Open(file, ManifestFormat::kMagic, ManifestFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    ManifestView opened;
    opened.m_entries = container.GetArray<ManifestEntry>(ManifestSection::Entries);
    opened.m_dependencies = container.GetArray<AssetId>(ManifestSection::Dependencies);
    opened.m_strings = AssetStrings(container.GetArray<std::byte>(ManifestSection::Strings));
    if (opened.m_entries.empty())
    {
        return AssetReadResult::Corrupt;
    }

    AssetId previous; // Zero, which no asset has: it also rejects that id.
    std::uint64_t dependencyCount = 0;
    for (const ManifestEntry& entry : opened.m_entries)
    {
        if (entry.m_id <= previous || entry.m_fileSize == 0 || entry.m_type == AssetType::Unknown ||
            !opened.m_strings.IsValid(entry.m_path))
        {
            return AssetReadResult::Corrupt;
        }
        const std::string_view path = opened.GetPath(entry);
        if (!AssetPath::IsValid(path) || AssetId::FromPath(path) != entry.m_id)
        {
            return AssetReadResult::Corrupt;
        }
        if (entry.m_firstDependency != dependencyCount ||
            entry.m_dependencyCount > opened.m_dependencies.size() - dependencyCount)
        {
            return AssetReadResult::Corrupt;
        }
        dependencyCount += entry.m_dependencyCount;
        previous = entry.m_id;
    }
    if (dependencyCount != opened.m_dependencies.size())
    {
        return AssetReadResult::Corrupt;
    }

    // Apart, because Find needs all the ids in order.
    for (const ManifestEntry& entry : opened.m_entries)
    {
        AssetId last;
        for (const AssetId dependency : opened.GetDependencies(entry))
        {
            if (dependency <= last || dependency == entry.m_id || opened.Find(dependency) == nullptr)
            {
                return AssetReadResult::Corrupt;
            }
            last = dependency;
        }
    }

    view = opened;
    return AssetReadResult::Success;
}

const ManifestEntry* ManifestView::Find(AssetId id) const noexcept
{
    const auto found = std::lower_bound(m_entries.begin(), m_entries.end(), id,
                                        [](const ManifestEntry& entry, AssetId key) { return entry.m_id < key; });
    return found != m_entries.end() && found->m_id == id ? &*found : nullptr;
}

} // namespace reality::core
