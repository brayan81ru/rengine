#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>

#include <cstdint>
#include <filesystem>
#include <string>

namespace reality::editor
{

// An asset as the browser and the asset fields show it: what it is called now and the id that scenes store.
struct AssetCatalogEntry
{
    core::AssetId m_id{};
    core::AssetType m_type = core::AssetType::Unknown;
    std::string m_path{}; // Where it is now: that of its source, or of what its source gave. "Props/Crate.glb".
    std::string m_name{};
    std::string m_folder{}; // Without '/' at the end. Empty: the root.
    std::string m_cookedPath{}; // The logical path whose hash is m_id: of its identity, so it never changes.
    std::filesystem::path m_file{}; // The source. Empty: something inside another source, or only in the manifest.
    bool m_isCooked = false; // It is in the manifest: it can be loaded.
    std::uint64_t m_cookedHash = 0; // CookedHashes: of its content and that of its dependencies. 0: not cooked.
};

} // namespace reality::editor
