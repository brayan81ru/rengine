#include <RealityAssetMeta/CookSettingsResolver.h>

#include <RealityAssetMeta/CookLayers.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityAssetMeta/CookTarget.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace reality::assetmeta
{

namespace
{

constexpr std::array kLayers{
    CookSettingsLayer::Project, CookSettingsLayer::ProjectPlatform, CookSettingsLayer::ProjectProfile,
    CookSettingsLayer::Asset,   CookSettingsLayer::AssetPlatform,   CookSettingsLayer::AssetProfile,
};

const CookSettingsPatch* Find(const CookLayers* layers, CookSettingsLayer layer, const CookTarget& target)
{
    if (layers == nullptr)
    {
        return nullptr;
    }
    switch (layer)
    {
    case CookSettingsLayer::Project:
    case CookSettingsLayer::Asset:
        return &layers->m_base;
    case CookSettingsLayer::ProjectPlatform:
    case CookSettingsLayer::AssetPlatform:
    {
        if (!target.m_platform)
        {
            return nullptr;
        }
        const auto found = layers->m_platforms.find(*target.m_platform);
        return found != layers->m_platforms.end() ? &found->second : nullptr;
    }
    default:
    {
        const auto found = layers->m_profiles.find(target.m_profile);
        return !target.m_profile.empty() && found != layers->m_profiles.end() ? &found->second : nullptr;
    }
    }
}

const CookSettingsPatch* Find(AssetImporterKind kind, const CookPolicy& policy, const CookLayers* asset,
                              CookSettingsLayer layer, const CookTarget& target)
{
    if (layer >= CookSettingsLayer::Asset)
    {
        return Find(asset, layer, target);
    }
    const auto project = policy.m_layers.find(kind);
    return project != policy.m_layers.end() ? Find(&project->second, layer, target) : nullptr;
}

// The settings that limit a size: the one that the project gives to a deployment profile caps those of the assets.
struct SizeLimit
{
    AssetImporterKind kind = AssetImporterKind::Texture;
    std::string_view path;
    std::uint32_t* (*get)(AssetCookSettings& settings) noexcept = nullptr;
};

constexpr std::array kSizeLimits{
    SizeLimit{AssetImporterKind::Texture, "MaxDimension",
              [](AssetCookSettings& settings) noexcept -> std::uint32_t* {
                  TextureCookSettings* const texture = std::get_if<TextureCookSettings>(&settings);
                  return texture != nullptr ? &texture->m_maxDimension : nullptr;
              }},
    SizeLimit{AssetImporterKind::Font, "MaxAtlasDimension",
              [](AssetCookSettings& settings) noexcept -> std::uint32_t* {
                  FontCookSettings* const font = std::get_if<FontCookSettings>(&settings);
                  return font != nullptr ? &font->m_maxAtlasDimension : nullptr;
              }},
};

std::optional<std::uint32_t> ReadLimit(const CookSettingsPatch* patch, const SizeLimit& limit)
{
    if (patch == nullptr || !patch->Has(limit.path))
    {
        return std::nullopt;
    }
    AssetCookSettings values = patch->GetValues();
    const std::uint32_t* const value = limit.get(values);
    return value != nullptr ? std::optional(*value) : std::nullopt;
}

} // namespace

AssetCookSettings CookSettingsResolver::Resolve(const core::TypeRegistry& types, AssetImporterKind kind,
                                                const AssetCookSettings& defaults, const CookPolicy& policy,
                                                const CookLayers* asset, const CookTarget& target,
                                                CookSettingsLayer last)
{
    AssetCookSettings result = defaults;
    for (const CookSettingsLayer layer : kLayers)
    {
        if (layer > last)
        {
            break;
        }
        if (const CookSettingsPatch* const patch = Find(kind, policy, asset, layer, target))
        {
            patch->ApplyTo(types, result);
        }
    }
    if (last >= CookSettingsLayer::ProjectProfile)
    {
        const CookSettingsPatch* const profile =
            Find(kind, policy, asset, CookSettingsLayer::ProjectProfile, target);
        for (const SizeLimit& limit : kSizeLimits)
        {
            const std::optional<std::uint32_t> cap = limit.kind == kind ? ReadLimit(profile, limit) : std::nullopt;
            if (cap)
            {
                std::uint32_t* const value = limit.get(result);
                *value = std::min(*value, *cap);
            }
        }
    }
    return result;
}

CookSettingsLayer CookSettingsResolver::FindLayer(AssetImporterKind kind, const CookPolicy& policy,
                                                  const CookLayers* asset, const CookTarget& target,
                                                  std::string_view path)
{
    CookSettingsLayer result = CookSettingsLayer::Default;
    for (const CookSettingsLayer layer : kLayers)
    {
        const CookSettingsPatch* const patch = Find(kind, policy, asset, layer, target);
        if (patch != nullptr && patch->Has(path))
        {
            result = layer;
        }
    }
    for (const SizeLimit& limit : kSizeLimits)
    {
        if (limit.kind != kind || limit.path != path || result <= CookSettingsLayer::ProjectProfile)
        {
            continue;
        }
        const auto cap = ReadLimit(Find(kind, policy, asset, CookSettingsLayer::ProjectProfile, target), limit);
        const auto own = ReadLimit(Find(kind, policy, asset, result, target), limit);
        if (cap && own && *cap < *own)
        {
            return CookSettingsLayer::ProjectProfile;
        }
    }
    return result;
}

} // namespace reality::assetmeta
