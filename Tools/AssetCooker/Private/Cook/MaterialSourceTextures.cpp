#include <Cook/MaterialSourceTextures.h>

#include <RealityCore/Formats/CorePbrMaterial.h>

#include <algorithm>
#include <string>

namespace reality::cooker
{

MaterialSourceTextures::MaterialSourceTextures(TextureLibrary& library)
    : m_library(library)
{
}

core::AssetId MaterialSourceTextures::Add(std::size_t source, TextureVariant variant)
{
    m_tokens.push_back({source, variant});
    return core::AssetId{m_tokens.size()};
}

std::optional<core::AssetId> MaterialSourceTextures::Find(std::string_view path, core::MaterialTextureUsage usage,
                                                          CookReport& report)
{
    const std::optional<std::size_t> image = m_library.FindByAssetPath(std::string(path), report);
    if (!image)
    {
        return std::nullopt;
    }
    switch (usage)
    {
    case core::MaterialTextureUsage::Color:
        return Add(*image, TextureVariant::Color);
    case core::MaterialTextureUsage::Data:
        return Add(*image, TextureVariant::Data);
    case core::MaterialTextureUsage::Normal:
        break;
    }
    const std::optional<bool> gray = m_library.IsGray(*image, report);
    if (!gray || *gray)
    {
        if (gray)
        {
            report.AddError("a texture needs a normal map, and \"" + std::string(path) +
                            "\" is a gray image, such as a height map");
        }
        return std::nullopt;
    }
    return Add(*image, TextureVariant::Normal);
}

void MaterialSourceTextures::Require(const assetmeta::MaterialSource& source,
                                     const assetmeta::MaterialDescription& description)
{
    for (const assetmeta::MaterialSourceTexture& texture : source.m_textures)
    {
        const auto& bound = description.m_textures;
        const auto found = std::find_if(bound.begin(), bound.end(), [&texture](const auto& candidate) {
            return candidate.m_name == texture.m_name;
        });
        const Token& token = m_tokens[found->m_texture.m_value - 1];
        // Which channels a shader reads is not known, except for the occlusion of Core_PBR, which is only the red one:
        // as in a model, so that an imported material cooks the same textures.
        const bool singleChannel = description.m_shader == core::CorePbrMaterial::kShader &&
                                   texture.m_name == core::CorePbrMaterial::kOcclusionTexture;
        m_library.Require(token.source, token.variant, singleChannel);
    }
}

std::vector<BoundTexture> MaterialSourceTextures::Bind(const assetmeta::MaterialDescription& description) const
{
    std::vector<BoundTexture> textures;
    for (const assetmeta::MaterialDescription::Texture& texture : description.m_textures)
    {
        const Token& token = m_tokens[texture.m_texture.m_value - 1];
        textures.push_back({texture.m_name, token.source, token.variant, texture.m_addressU, texture.m_addressV,
                            texture.m_filter, texture.m_texCoordSet});
    }
    return textures;
}

} // namespace reality::cooker
