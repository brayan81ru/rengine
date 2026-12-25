#pragma once

#include <RealityAssetMeta/AssetImporterKind.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// The identities of all the sources of a project, to find what the text files name by path after something has moved.
//
// A path in a text (texture of a .rmaterial, parent of a .rmatinst, slot of a model) means, in this order:
//   1. the cooked asset with that path, which is an identity path;
//   2. the one of the source that is now there: TranslateCurrentPath.
// If both exist and are different, the first one, with a warning. New references are written as identity paths.
//
// Ownership: a run of the cooker, or the catalog of the editor. Threads: one while it is filled; then const, from any.
class AssetIdentityIndex
{
public:
    // false, and it is not added, if another source of the importer has the identity, ignoring the case: a copy made with its
    // .rmeta, or two sources with the same name. GetSource says which.
    bool Add(AssetImporterKind kind, std::string sourcePath, std::string identity);

    // The source with an identity, ignoring the case. Empty: none.
    std::string_view GetSource(AssetImporterKind kind, std::string_view identity) const noexcept;

    // The identity path of an asset path written with the current place of its source: with "Props/Crate.glb" moved to
    // "Village/Crate.glb", "Village/Crate/Planks.rmat" gives "Props/Crate/Planks.rmat". The source with the longest path
    // decides, among those that can give an asset of that extension. Empty: no source is there. Case sensitive.
    std::optional<std::string> TranslateCurrentPath(std::string_view assetPath) const;

    // For a new asset: the one of its path or, if it is taken, with "#2", "#3"...
    std::string MakeUnique(AssetImporterKind kind, std::string_view sourcePath) const;

private:
    struct Entry
    {
        AssetImporterKind kind = AssetImporterKind::Material;
        std::string sourcePath{};
        std::string identity{};
    };

    std::vector<Entry> m_entries;
    std::multimap<std::string, std::size_t, std::less<>> m_byIdentity; // In lower case.
    std::multimap<std::string, std::size_t, std::less<>> m_byStem; // Current path without extension.
};

} // namespace reality::assetmeta
