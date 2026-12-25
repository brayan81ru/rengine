#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityAssetMeta/CookSettingsResolver.h>

#include <RealityCore/Reflection/TypeRegistry.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <variant>

using namespace reality::assetmeta;
using reality::core::TypeRegistry;

namespace
{

constexpr AssetImporterKind kTexture = AssetImporterKind::Texture;

struct Project
{
    Project()
    {
        AssetMetaTypes::Register(types);
        types.Freeze();
        policy.m_layers.emplace(kTexture, CookLayers{CookSettingsPatch(kTexture), {}, {}});
    }

    CookSettingsPatch Patch(std::string_view path, std::uint32_t value) const
    {
        TextureCookSettings settings;
        (path == "MaxDimension" ? settings.m_maxDimension : settings.m_refinePasses) = value;
        CookSettingsPatch patch(kTexture);
        REQUIRE(patch.Set(types, path, settings));
        return patch;
    }

    // The patch of a layer, so that it can be filled.
    CookSettingsPatch& Layer(CookSettingsLayer layer)
    {
        CookLayers& project = policy.m_layers.at(kTexture);
        switch (layer)
        {
        case CookSettingsLayer::Project:
            return project.m_base;
        case CookSettingsLayer::ProjectPlatform:
            return project.m_platforms.try_emplace(CookPlatform::Linux, kTexture).first->second;
        case CookSettingsLayer::ProjectProfile:
            return project.m_profiles.try_emplace("Demo", kTexture).first->second;
        case CookSettingsLayer::Asset:
            return asset.m_base;
        case CookSettingsLayer::AssetPlatform:
            return asset.m_platforms.try_emplace(CookPlatform::Linux, kTexture).first->second;
        default:
            return asset.m_profiles.try_emplace("Demo", kTexture).first->second;
        }
    }

    TextureCookSettings Resolve(CookSettingsLayer last = CookSettingsLayer::AssetProfile) const
    {
        TextureCookSettings defaults;
        defaults.m_refinePasses = 1;
        return std::get<TextureCookSettings>(
            CookSettingsResolver::Resolve(types, kTexture, defaults, policy, &asset, target, last));
    }

    TypeRegistry types;
    CookPolicy policy;
    CookLayers asset{CookSettingsPatch(kTexture), {}, {}};
    CookTarget target{CookPlatform::Linux, "Demo"};
};

} // namespace

TEST_CASE("Each layer wins over the previous one")
{
    Project project;
    CHECK(project.Resolve().m_refinePasses == 1);
    std::uint32_t value = 2;
    for (const CookSettingsLayer layer :
         {CookSettingsLayer::Project, CookSettingsLayer::ProjectPlatform, CookSettingsLayer::ProjectProfile,
          CookSettingsLayer::Asset, CookSettingsLayer::AssetPlatform, CookSettingsLayer::AssetProfile})
    {
        CAPTURE(value);
        project.Layer(layer) = project.Patch("RefinePasses", value);
        CHECK(project.Resolve().m_refinePasses == value);
        CHECK(CookSettingsResolver::FindLayer(kTexture, project.policy, &project.asset, project.target,
                                              "RefinePasses") == layer);
        ++value;
    }
    CHECK(project.Resolve(CookSettingsLayer::AssetPlatform).m_refinePasses == 6);
    // Without a target, only the layers that are common to all.
    project.target = {};
    CHECK(project.Resolve().m_refinePasses == 5);
}

TEST_CASE("The size limit of a deployment profile caps what the asset says")
{
    Project project;
    project.Layer(CookSettingsLayer::ProjectProfile) = project.Patch("MaxDimension", 2048);
    for (const CookSettingsLayer layer : {CookSettingsLayer::Asset, CookSettingsLayer::AssetProfile})
    {
        project.asset = {CookSettingsPatch(kTexture), {}, {}};
        project.Layer(layer) = project.Patch("MaxDimension", 4096);
        CHECK(project.Resolve().m_maxDimension == 2048);
        CHECK(CookSettingsResolver::FindLayer(kTexture, project.policy, &project.asset, project.target,
                                              "MaxDimension") == CookSettingsLayer::ProjectProfile);
        project.Layer(layer) = project.Patch("MaxDimension", 1024);
        CHECK(project.Resolve().m_maxDimension == 1024);
        CHECK(CookSettingsResolver::FindLayer(kTexture, project.policy, &project.asset, project.target,
                                              "MaxDimension") == layer);
    }
    // Only a profile caps: the other layers of the project lose against the asset.
    project.target = {CookPlatform::Linux, ""};
    project.Layer(CookSettingsLayer::Project) = project.Patch("MaxDimension", 512);
    project.asset.m_base = project.Patch("MaxDimension", 4096);
    CHECK(project.Resolve().m_maxDimension == 4096);
}
