#pragma once

#include <cstdint>

namespace reality::core
{

// Kind of a cooked asset, as stored in the manifest. Never reuse nor renumber a value: append.
enum class AssetType : std::uint32_t
{
    Unknown = 0, // Never stored.
    Mesh = 1, // .rmesh, see MeshFormat.
    Texture = 2, // .dds, see DdsFileHeader.
    Material = 3, // .rmat, see MaterialFormat.
    Font = 4, // .rfont, see FontFormat.
    Scene = 5, // .rscene, see SceneFormat.
    Prefab = 6, // .rprefab, see SceneFormat.
};

} // namespace reality::core
