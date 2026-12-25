#include <Import/ImportedTextureBinder.h>

#include <Material/CorePbrSlot.h>
#include <Texture/ImageDecoder.h>

#include <algorithm>
#include <optional>
#include <utility>

namespace reality::cooker
{

ImportedTextureBinder::ImportedTextureBinder(const std::filesystem::path& root, const SourceFile& source,
                                             const ScanResult& sources, const ImportedModel& model,
                                             const std::string& folder, const std::string& identity,
                                             const SourceCatalog& catalog, ImportedAssetMeta& metadata,
                                             const CookSettings& settings, CookReport& report)
    : m_source(source), m_identity(identity), m_model(model), m_settings(settings), m_report(report),
      m_library(root, sources.images, settings, &catalog),
      m_extractor(root, folder, identity, sources.images, settings.maxSourceBytes, catalog, metadata)
{
}

std::vector<assetmeta::MaterialSourceTexture> ImportedTextureBinder::Bind(const ImportedMaterial& material)
{
    std::vector<assetmeta::MaterialSourceTexture> bound;
    for (const ImportedTexture& texture : material.textures)
    {
        const bool isNormal =
            texture.slot == MaterialTextureSlot::Normal || texture.slot == MaterialTextureSlot::Bump;
        std::optional<std::string> path;
        if (texture.reference.starts_with('*'))
        {
            const auto image = std::find_if(
                m_model.embedded.begin(), m_model.embedded.end(),
                [&texture](const EmbeddedImage& candidate) { return candidate.reference == texture.reference; });
            if (image == m_model.embedded.end())
            {
                m_report.AddError("a material refers to an embedded texture that the model does not have");
                continue;
            }
            if (isNormal && !CanBeNormal(image->data, image->name, texture))
            {
                continue;
            }
            path = m_extractor.Extract(*image, static_cast<std::size_t>(image - m_model.embedded.begin()), m_report);
        }
        else
        {
            const std::optional<std::size_t> found =
                m_library.Find(m_source.relativePath, m_identity, texture.reference,
                               m_source.format == SourceFormat::Glb, m_report);
            if (!found)
            {
                continue;
            }
            if (isNormal)
            {
                const std::optional<bool> gray = m_library.IsGray(*found, m_report);
                if (!gray)
                {
                    continue;
                }
                if (*gray)
                {
                    WarnGray(texture);
                    continue;
                }
            }
            path = m_library.GetStem(*found) + ".dds";
        }
        if (!path)
        {
            continue;
        }
        assetmeta::MaterialSourceTexture result;
        result.m_name = CorePbrSlot::GetTextureName(texture.slot);
        result.m_path = std::move(*path);
        result.m_addressU = texture.addressU;
        result.m_addressV = texture.addressV;
        result.m_filter = texture.filter;
        result.m_texCoordSet = texture.texCoordSet;
        bound.push_back(std::move(result));
    }
    return bound;
}

bool ImportedTextureBinder::CanBeNormal(std::span<const std::byte> data, const std::string& name,
                                        const ImportedTexture& texture)
{
    std::string error;
    std::string warning;
    const auto image = ImageDecoder::Decode(data, name, m_settings.texture.maxPixels, error, warning);
    if (!image)
    {
        m_report.AddError("an embedded texture cannot be read: " + error);
        return false;
    }
    if (image->isGray)
    {
        WarnGray(texture);
    }
    return !image->isGray;
}

// A gray image is a height map: a .rmaterial cannot use it as a normal map.
void ImportedTextureBinder::WarnGray(const ImportedTexture& texture)
{
    m_report.AddWarning("the normal or bump map \"" + texture.reference +
                        "\" is a gray image, such as a height map: it is left out");
}

} // namespace reality::cooker
