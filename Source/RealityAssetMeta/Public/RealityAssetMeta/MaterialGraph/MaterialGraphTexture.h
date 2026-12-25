#pragma once

#include <RealityAssetMeta/Material/MaterialSourceTexture.h>
#include <RealityCore/Material/MaterialTextureUsage.h>
#include <RealityCore/Reflection/Metadata.h>

namespace reality::assetmeta
{

// A public texture of a material graph: the nodes "Texture.*" read it by its name, and an instance may replace it.
struct MaterialGraphTexture
{
    // The name, which no parameter may have either, the image of the master and how it is sampled. m_path may be empty: the
    // shader then reads what docs/formats/rmatgraph.md says for the use.
    MaterialSourceTexture m_source{};
    core::MaterialTextureUsage m_usage = core::MaterialTextureUsage::Color;
    core::Metadata m_metadata{}; // As in MaterialGraphParameter.

    friend bool operator==(const MaterialGraphTexture&, const MaterialGraphTexture&) = default;
};

} // namespace reality::assetmeta
