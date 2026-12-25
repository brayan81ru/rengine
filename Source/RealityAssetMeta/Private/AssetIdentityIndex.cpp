#include <RealityAssetMeta/AssetIdentityIndex.h>

#include <RealityAssetMeta/AssetIdentity.h>

#include <algorithm>
#include <initializer_list>

namespace reality::assetmeta
{

namespace
{

std::string Lower(std::string_view text)
{
    std::string lower(text);
    for (char& c : lower)
    {
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return lower;
}

bool IsOneOf(std::string_view text, std::initializer_list<std::string_view> values) noexcept
{
    return std::find(values.begin(), values.end(), text) != values.end();
}

// Whether a source of the kind at stem can give the asset. rest: what follows the stem.
bool CanGive(AssetImporterKind kind, std::string_view rest) noexcept
{
    const std::size_t dot = rest.find_last_of('.');
    const std::string_view extension = dot == std::string_view::npos ? std::string_view() : rest.substr(dot);
    switch (kind)
    {
    case AssetImporterKind::Model:
        return rest == ".rmesh" || (rest.starts_with('/') && IsOneOf(extension, {".rmat", ".dds"}));
    case AssetImporterKind::Texture:
        return IsOneOf(rest, {".dds", "_linear.dds", "_normal.dds"});
    case AssetImporterKind::Font:
        return IsOneOf(rest, {".rfont", "/Atlas.dds"});
    case AssetImporterKind::Material:
        return rest == ".rmat";
    case AssetImporterKind::Scene:
        return rest == ".rscene";
    case AssetImporterKind::Prefab:
        return rest == ".rprefab";
    }
    return false;
}

} // namespace

bool AssetIdentityIndex::Add(AssetImporterKind kind, std::string sourcePath, std::string identity)
{
    if (!GetSource(kind, identity).empty())
    {
        return false;
    }
    const std::size_t index = m_entries.size();
    m_byIdentity.emplace(Lower(identity), index);
    m_byStem.emplace(AssetIdentity::FromSourcePath(sourcePath), index);
    m_entries.push_back({kind, std::move(sourcePath), std::move(identity)});
    return true;
}

std::string_view AssetIdentityIndex::GetSource(AssetImporterKind kind, std::string_view identity) const noexcept
{
    const std::string lower = Lower(identity);
    const auto [first, last] = m_byIdentity.equal_range(lower);
    for (auto found = first; found != last; ++found)
    {
        if (m_entries[found->second].kind == kind)
        {
            return m_entries[found->second].sourcePath;
        }
    }
    return {};
}

std::optional<std::string> AssetIdentityIndex::TranslateCurrentPath(std::string_view assetPath) const
{
    // From the longest stem that the path can start with.
    for (std::size_t length = assetPath.size(); length > 0; --length)
    {
        const std::string_view rest = assetPath.substr(length);
        const auto [first, last] = m_byStem.equal_range(assetPath.substr(0, length));
        const Entry* best = nullptr;
        for (auto found = first; found != last; ++found)
        {
            const Entry& entry = m_entries[found->second];
            if (CanGive(entry.kind, rest) && (best == nullptr || entry.sourcePath.size() > best->sourcePath.size()))
            {
                best = &entry;
            }
        }
        if (best != nullptr)
        {
            return best->identity + std::string(rest);
        }
    }
    return std::nullopt;
}

std::string AssetIdentityIndex::MakeUnique(AssetImporterKind kind, std::string_view sourcePath) const
{
    const std::string base = AssetIdentity::FromSourcePath(sourcePath);
    std::string identity = base;
    for (std::size_t number = 2; !GetSource(kind, identity).empty(); ++number)
    {
        identity = base + "#" + std::to_string(number);
    }
    return identity;
}

} // namespace reality::assetmeta
