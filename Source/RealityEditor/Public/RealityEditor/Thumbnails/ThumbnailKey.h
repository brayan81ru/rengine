#pragma once

#include <cstdint>

namespace reality::editor
{

struct AssetCatalogEntry;

// Which image a thumbnail is: two assets, or two versions of one, with the same key look the same. The name of its file in
// ThumbnailDiskCache.
//
// A hash of kVersion, of the type and AssetCatalogEntry::m_cookedHash, and of what the stage reads: the size, the CVars
// sys.Editor.Preview.* and the text of the fonts. Not of the r.* CVars: a thumbnail made with other shadows is still good.
//
// A value type. Threads: Make, the Game Thread.
struct ThumbnailKey
{
    // Raise it when ThumbnailStage or the renderer changes what the images look like.
    static constexpr std::uint32_t kVersion = 1;

    std::uint64_t m_value = 0; // 0: there is no thumbnail, such as of an asset that has not been cooked.

    static ThumbnailKey Make(const AssetCatalogEntry& entry);

    friend bool operator==(const ThumbnailKey&, const ThumbnailKey&) = default;
};

} // namespace reality::editor
