#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>

#include <cstddef>
#include <vector>

namespace reality::core
{
class MaterialView;
struct GeneratedMaterialShader;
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

    // The same bytes for the same content, whatever the order of its lists. shader: of the master of a material graph,
    // whose program goes inside; material is then named after its own asset path and has every parameter.
    static std::vector<std::byte> Write(const MaterialDescription& material,
                                        const core::GeneratedMaterialShader* shader = nullptr);

    // The opposite: a parent that has no source, such as a material that a model generates. Its lists, sorted.
    static MaterialDescription Read(const core::MaterialView& material);
};

} // namespace reality::assetmeta
