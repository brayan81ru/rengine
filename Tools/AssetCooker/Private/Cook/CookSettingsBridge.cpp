#include <Cook/CookSettingsBridge.h>

#include <array>
#include <cstddef>
#include <string_view>
#include <variant>

namespace reality::cooker
{

namespace
{

// The names of the CVars, in the order of each enum of RealityAssetMeta.
constexpr std::array<std::string_view, 6> kColorFormats{"auto", "bc1", "bc2", "bc3", "bc7", "rgba8"};
constexpr std::array<std::string_view, 8> kDataFormats{"auto", "bc1", "bc2", "bc3", "bc4", "bc5", "bc7", "rgba8"};
constexpr std::array<std::string_view, 4> kNormalFormats{"auto", "bc5", "bc7", "rgba8"};
constexpr std::array<std::string_view, 3> kHdrFormats{"auto", "bc6h", "rgba16f"};

// Auto for an unknown name, which the cooker has refused before (TextureEncoder::GetSettingsError).
template <class Enum, std::size_t Size>
Enum Find(const std::array<std::string_view, Size>& names, std::string_view name) noexcept
{
    for (std::size_t i = 0; i < Size; ++i)
    {
        if (names[i] == name)
        {
            return static_cast<Enum>(i);
        }
    }
    return Enum::Auto;
}

} // namespace

assetmeta::AssetCookSettings CookSettingsBridge::FromRun(assetmeta::AssetImporterKind kind, const CookSettings& run)
{
    switch (kind)
    {
    case assetmeta::AssetImporterKind::Texture:
    {
        const TextureSettings& from = run.texture;
        assetmeta::TextureCookSettings to;
        to.m_colorFormat = Find<assetmeta::TextureColorFormat>(kColorFormats, from.colorFormat);
        to.m_dataFormat = Find<assetmeta::TextureDataFormat>(kDataFormats, from.dataFormat);
        to.m_normalFormat = Find<assetmeta::TextureNormalFormat>(kNormalFormats, from.normalFormat);
        to.m_hdrFormat = Find<assetmeta::TextureHdrFormat>(kHdrFormats, from.hdrFormat);
        to.m_generateMips = from.generateMips;
        to.m_alphaWeightedMips = from.alphaWeightedMips;
        to.m_maxDimension = from.maxDimension;
        to.m_refinePasses = from.refinePasses;
        return to;
    }
    case assetmeta::AssetImporterKind::Model:
    {
        assetmeta::ModelCookSettings to;
        to.m_lodCount = run.lodCount;
        to.m_lodTriangleRatio = run.lodTriangleRatio;
        to.m_lodMaxRelativeError = run.lodMaxRelativeError;
        to.m_overdrawThreshold = run.overdrawThreshold;
        to.m_clusters.m_isEnabled = run.clusters.isEnabled;
        to.m_clusters.m_minTriangles = run.clusters.minTriangles;
        to.m_clusters.m_groupSize = run.clusters.groupSize;
        to.m_clusters.m_simplifyRatio = run.clusters.simplifyRatio;
        to.m_clusters.m_stuckRatio = run.clusters.stuckRatio;
        to.m_clusters.m_coneWeight = run.clusters.coneWeight;
        return to;
    }
    case assetmeta::AssetImporterKind::Font:
    {
        assetmeta::FontCookSettings to;
        to.m_emSize = run.font.emSize;
        to.m_distanceRange = run.font.distanceRange;
        to.m_maxAtlasDimension = run.font.maxAtlasDimension;
        to.m_characters = run.font.characters;
        return to;
    }
    default:
        return std::monostate{};
    }
}

void CookSettingsBridge::Apply(const assetmeta::AssetCookSettings& asset, CookSettings& target)
{
    if (const auto* const texture = std::get_if<assetmeta::TextureCookSettings>(&asset))
    {
        TextureSettings& to = target.texture;
        to.colorFormat = kColorFormats[static_cast<std::size_t>(texture->m_colorFormat)];
        to.dataFormat = kDataFormats[static_cast<std::size_t>(texture->m_dataFormat)];
        to.normalFormat = kNormalFormats[static_cast<std::size_t>(texture->m_normalFormat)];
        to.hdrFormat = kHdrFormats[static_cast<std::size_t>(texture->m_hdrFormat)];
        to.generateMips = texture->m_generateMips;
        to.alphaWeightedMips = texture->m_alphaWeightedMips;
        to.maxDimension = texture->m_maxDimension;
        to.refinePasses = texture->m_refinePasses;
    }
    else if (const auto* const model = std::get_if<assetmeta::ModelCookSettings>(&asset))
    {
        target.lodCount = model->m_lodCount;
        target.lodTriangleRatio = model->m_lodTriangleRatio;
        target.lodMaxRelativeError = model->m_lodMaxRelativeError;
        target.overdrawThreshold = model->m_overdrawThreshold;
        target.clusters.isEnabled = model->m_clusters.m_isEnabled;
        target.clusters.minTriangles = model->m_clusters.m_minTriangles;
        target.clusters.groupSize = model->m_clusters.m_groupSize;
        target.clusters.simplifyRatio = model->m_clusters.m_simplifyRatio;
        target.clusters.stuckRatio = model->m_clusters.m_stuckRatio;
        target.clusters.coneWeight = model->m_clusters.m_coneWeight;
    }
    else if (const auto* const font = std::get_if<assetmeta::FontCookSettings>(&asset))
    {
        target.font.emSize = font->m_emSize;
        target.font.distanceRange = font->m_distanceRange;
        target.font.maxAtlasDimension = font->m_maxAtlasDimension;
        target.font.characters = font->m_characters;
    }
}

} // namespace reality::cooker
