#include <Material/MaterialAssetBuilder.h>

#include <RealityAssetMeta/Material/MaterialWriter.h>

#include <RealityCore/Formats/AssetId.h>

#include <algorithm>

namespace reality::cooker
{

CookedAsset MaterialAssetBuilder::Build(const PendingMaterial& pending, const TextureLibrary& textures)
{
    CookedAsset asset;
    asset.path = pending.path;
    asset.type = core::AssetType::Material;
    assetmeta::MaterialDescription material = pending.material;
    material.m_textures.clear();
    for (const BoundTexture& bound : pending.textures)
    {
        const core::AssetId texture = core::AssetId::FromPath(textures.GetPath(bound.source, bound.variant));
        material.m_textures.push_back(
            {bound.name, texture, bound.addressU, bound.addressV, bound.filter, bound.texCoordSet});
        asset.dependencies.push_back(texture);
    }
    if (material.m_parent != core::AssetId{})
    {
        asset.dependencies.push_back(material.m_parent);
    }
    std::sort(asset.dependencies.begin(), asset.dependencies.end());
    asset.dependencies.erase(std::unique(asset.dependencies.begin(), asset.dependencies.end()),
                             asset.dependencies.end());
    asset.bytes = assetmeta::MaterialWriter::Write(material, pending.program.get());
    return asset;
}

} // namespace reality::cooker
