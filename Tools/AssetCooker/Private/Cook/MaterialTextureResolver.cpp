#include <Cook/MaterialTextureResolver.h>

#include <Material/CorePbrSlot.h>
#include <Output/LogicalPath.h>
#include <Texture/ImageDecoder.h>

#include <utility>

namespace reality::cooker
{

MaterialTextureResolver::MaterialTextureResolver(TextureLibrary& library, std::string modelPath, std::string identity,
                                                 SourceFormat format, std::vector<EmbeddedImage>& embedded)
    : m_library(library), m_modelPath(std::move(modelPath)), m_identity(std::move(identity)), m_format(format),
      m_embedded(embedded)
{
}

std::optional<std::size_t> MaterialTextureResolver::FindSource(const std::string& reference, CookReport& report)
{
    if (!reference.starts_with('*'))
    {
        return m_library.Find(m_modelPath, m_identity, reference, m_format == SourceFormat::Glb, report);
    }
    if (const auto found = m_added.find(reference); found != m_added.end())
    {
        return found->second;
    }
    for (std::size_t i = 0; i < m_embedded.size(); ++i)
    {
        EmbeddedImage& image = m_embedded[i];
        if (image.reference != reference)
        {
            continue;
        }
        std::string name = image.name;
        if (ImageDecoder::IsImagePath(name))
        {
            name.resize(name.find_last_of('.'));
        }
        const std::string fileName = LogicalPath::UniqueFileName(name.empty() ? "Texture" + std::to_string(i) : name,
                                                                 i, m_names);
        const std::size_t source =
            m_library.AddEmbedded(m_identity + "/" + fileName, std::move(image.data), m_modelPath);
        m_added.emplace(reference, source);
        return source;
    }
    report.AddError("a material refers to an embedded texture that the model does not have");
    return std::nullopt;
}

std::vector<BoundTexture> MaterialTextureResolver::Resolve(const ImportedMaterial& material, CookReport& report)
{
    std::vector<BoundTexture> bound;
    for (const ImportedTexture& texture : material.textures)
    {
        const std::optional<std::size_t> source = FindSource(texture.reference, report);
        if (!source)
        {
            continue;
        }
        BoundTexture result;
        result.source = *source;
        result.name = CorePbrSlot::GetTextureName(texture.slot);
        result.addressU = texture.addressU;
        result.addressV = texture.addressV;
        result.filter = texture.filter;
        result.texCoordSet = texture.texCoordSet;
        bool singleChannel = false;
        switch (texture.slot)
        {
        case MaterialTextureSlot::BaseColor:
        case MaterialTextureSlot::Emissive:
            break;
        case MaterialTextureSlot::MetallicRoughness:
            result.variant = TextureVariant::Data;
            break;
        case MaterialTextureSlot::Occlusion:
            result.variant = TextureVariant::Data;
            singleChannel = true;
            break;
        case MaterialTextureSlot::Normal:
            result.variant = TextureVariant::Normal;
            break;
        case MaterialTextureSlot::Bump:
        {
            const std::optional<bool> gray = m_library.IsGray(*source, report);
            if (!gray || *gray)
            {
                if (gray)
                {
                    report.AddWarning("the bump map \"" + texture.reference +
                                      "\" is a height map, which is not cooked as a normal map");
                }
                continue;
            }
            result.variant = TextureVariant::Normal;
            break;
        }
        }
        m_library.Require(result.source, result.variant, singleChannel);
        bound.push_back(result);
    }
    return bound;
}

} // namespace reality::cooker
