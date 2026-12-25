#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>

#include <cstddef>
#include <vector>

namespace reality::core
{
class MaterialView;
}

namespace reality::assetmeta
{

// The bytes of a .rmat (docs/formats/rmat.md). The cooker writes them in a file; the editor opens them in memory with
// core::AssetLoader::Open, to draw a material that has not been saved exactly as the game will.
//
// Stateless. Threads: safe from any thread.
class MaterialWriter
{
public:
    MaterialWriter() = delete;

    // The same bytes for the same content, whatever the order of its lists.
    static std::vector<std::byte> Write(const MaterialDescription& material);

    // The opposite: a parent that has no source, such as a material that a model generates. Its lists, sorted.
    static MaterialDescription Read(const core::MaterialView& material);
};

} // namespace reality::assetmeta
