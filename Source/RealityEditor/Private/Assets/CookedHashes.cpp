#include <RealityEditor/Assets/CookedHashes.h>

#include <RealityCore/Assets/ManifestView.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <algorithm>
#include <span>
#include <vector>

namespace reality::editor
{
namespace
{

struct Walk
{
    const core::ManifestView& manifest;
    std::unordered_map<std::uint64_t, std::uint64_t> hashes{}; // 0: being computed.

    std::uint64_t Of(core::AssetId id)
    {
        const core::ManifestEntry* const entry = manifest.Find(id);
        if (entry == nullptr)
        {
            return id.m_value;
        }
        const auto [found, isNew] = hashes.try_emplace(id.m_value, 0);
        if (!isNew)
        {
            return found->second != 0 ? found->second : id.m_value; // In a cycle.
        }
        const auto dependencies = manifest.GetDependencies(*entry);
        std::vector<core::AssetId> sorted(dependencies.begin(), dependencies.end());
        std::ranges::sort(sorted, {}, &core::AssetId::m_value);
        std::vector<std::uint64_t> values{entry->m_contentHash};
        values.reserve(sorted.size() + 1);
        for (const core::AssetId dependency : sorted)
        {
            values.push_back(Of(dependency));
        }
        const std::uint64_t hash =
            std::max<std::uint64_t>(core::Fnv1a64::Hash(std::as_bytes(std::span(values))), 1);
        hashes[id.m_value] = hash;
        return hash;
    }
};

} // namespace

std::unordered_map<std::uint64_t, std::uint64_t> CookedHashes::Compute(const core::ManifestView& manifest)
{
    Walk walk{.manifest = manifest};
    for (const core::ManifestEntry& entry : manifest.GetEntries())
    {
        static_cast<void>(walk.Of(entry.m_id));
    }
    return std::move(walk.hashes);
}

} // namespace reality::editor
