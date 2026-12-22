#pragma once

#include <cstdint>

namespace reality::core
{

// Constants of .rscene and .rprefab, containers of the sections in SceneSection. See AssetFileHeader.
//
// Unlike the other formats, they are not made from a source: the file that the editor saves is the one that the game
// reads, and the cooker only checks and copies it. So their content must survive the changes of the components, which
// is what the archive inside is for (ArchiveHeader), and the version of this container must practically never change.
//
// Core knows the container, with the assets that the file needs. Only RealityEngine knows what is in the archive: an
// engine::SceneData. The two formats only differ in the magic and in the rules of engine::SceneData.
struct SceneFormat
{
    static constexpr std::uint32_t kSceneMagic = 0x4E435352; // "RSCN"
    static constexpr std::uint32_t kPrefabMagic = 0x42465052; // "RPFB"
    static constexpr std::uint16_t kVersion = 1;
};

} // namespace reality::core
