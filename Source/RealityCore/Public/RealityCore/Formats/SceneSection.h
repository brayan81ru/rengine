#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a .rscene or a .rprefab. Never reuse nor renumber a value: append.
// Both have m_index zero and kFlagRequired.
enum class SceneSection : std::uint32_t
{
    // AssetId[], strictly increasing and without zeros: every asset that the archive names, prefabs included. Absent
    // if there is none. For the manifest, so that nobody has to understand the archive to know what to load.
    Dependencies = 1,
    Archive = 2, // Bytes, with an ArchiveHeader at the start.
};

} // namespace reality::core
