#include "ScopedTempDirectory.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityAssetMeta/CookSettingsResolver.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Commands/PropertyOverrideCommand.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::editor;

namespace
{

std::uint32_t ReadSize(const PropertyHandle& property)
{
    const PropertyReading reading = property.Read();
    const std::uint32_t* const value = reading.m_value.Get<std::uint32_t>();
    REQUIRE(value != nullptr);
    return *value;
}

void SetSize(AssetMetaDocument& document, const PropertyHandle& property, std::uint32_t size)
{
    PropertyValue value = document.GetSource().ReadDefault(property.GetAddress());
    *value.Get<std::uint32_t>() = size;
    CHECK(document.GetSession().SetOnce(property, value) == PropertyWriteResult::Success);
}

void Override(AssetMetaDocument& document, const PropertyHandle& property, bool isOverridden)
{
    const std::vector<PropertyObject> objects(property.GetObjects().begin(), property.GetObjects().end());
    document.GetHistory().Push("Override",
                               std::make_unique<PropertyOverrideCommand>(document.GetSource(), document.GetSource(),
                                                                         property.GetAddress(), objects, isOverridden));
}

assetmeta::CookPolicy DemoPolicy(const core::TypeRegistry& types)
{
    assetmeta::CookPolicy policy;
    policy.m_profiles.push_back({"Demo", assetmeta::CookPlatform::Windows});
    assetmeta::AssetCookSettings settings = assetmeta::TextureCookSettings{};
    std::get<assetmeta::TextureCookSettings>(settings).m_maxDimension = 2048;
    assetmeta::CookLayers layers{assetmeta::CookSettingsPatch(assetmeta::AssetImporterKind::Texture), {}, {}};
    assetmeta::CookSettingsPatch demo(assetmeta::AssetImporterKind::Texture);
    REQUIRE(demo.Set(types, "MaxDimension", settings));
    layers.m_profiles.emplace("Demo", std::move(demo));
    policy.m_layers.emplace(assetmeta::AssetImporterKind::Texture, std::move(layers));
    return policy;
}

} // namespace

TEST_CASE("Asset settings: ten textures, undo of value and override, and nothing written until Apply")
{
    ScopedTempDirectory directory;
    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();
    std::vector<std::string> paths;
    std::vector<PropertyObject> objects;
    for (int i = 0; i < 10; ++i)
    {
        paths.push_back("T" + std::to_string(i) + ".png");
        objects.push_back({static_cast<std::uint64_t>(i) + 1});
    }
    std::vector<std::string> errors;
    const auto document = AssetMetaDocument::Open(types, directory.GetPath(), paths, DemoPolicy(types), errors);
    REQUIRE(document != nullptr);
    AssetMetaPropertySource& source = document->GetSource();
    const PropertyHandle size(source, objects, {"Cook", "MaxDimension"});
    const PropertyHandle demo(source, objects, {"Profile/Demo", "MaxDimension"});

    CHECK(size.IsReadOnly());
    CHECK(ReadSize(size) == 16384);
    CHECK(ReadSize(demo) == 2048);

    Override(*document, size, true);
    SetSize(*document, size, 4096);
    CHECK(ReadSize(size) == 4096);
    CHECK(ReadSize(demo) == 2048); // The profile caps the asset.
    CHECK_FALSE(source.GetLimit(objects[0], demo.GetAddress()).empty());

    // An override over the limit keeps its value, and undo and redo lose nothing.
    Override(*document, demo, true);
    SetSize(*document, demo, 8192);
    CHECK(ReadSize(demo) == 8192);
    Override(*document, demo, false);
    CHECK(ReadSize(demo) == 2048);
    REQUIRE(document->GetHistory().Undo());
    CHECK(source.IsOverridden(objects[9], demo.GetAddress()));
    CHECK(ReadSize(demo) == 8192);
    while (document->GetHistory().Undo())
    {
    }
    CHECK_FALSE(document->IsModified());
    CHECK_FALSE(source.IsOverridden(objects[0], size.GetAddress()));
    while (document->GetHistory().Redo())
    {
    }
    CHECK(ReadSize(size) == 4096);
    CHECK_FALSE(source.IsOverridden(objects[0], demo.GetAddress()));

    CHECK_FALSE(std::filesystem::exists(directory.GetPath() / "T0.png.rmeta"));
    CHECK(document->Apply(errors).size() == 10);
    CHECK(errors.empty());
    CHECK_FALSE(document->IsModified());

    // What is shown is what the cooker resolves from the file.
    const auto read = AssetMetaDocument::Open(types, directory.GetPath(), paths, DemoPolicy(types), errors);
    REQUIRE(read != nullptr);
    const assetmeta::CookPolicy& policy = read->GetPolicy();
    const auto cooked = assetmeta::CookSettingsResolver::Resolve(
        types, assetmeta::AssetImporterKind::Texture, assetmeta::TextureCookSettings{}, policy,
        &read->GetAssets()[0].m_meta.m_cook, *policy.MakeTarget("Demo"));
    CHECK(std::get<assetmeta::TextureCookSettings>(cooked).m_maxDimension == ReadSize(demo));

    // A file changed in the disk is not replaced, and an invalid one is not opened.
    SetSize(*document, size, 1024);
    REQUIRE(core::FileSystem::WriteText(directory.GetPath() / "T0.png.rmeta", "{"));
    CHECK(document->Apply(errors).size() == 9);
    CHECK(errors.size() == 1);
    CHECK(document->IsModified());
    CHECK(core::FileSystem::ReadText(directory.GetPath() / "T0.png.rmeta") == "{");
    CHECK(AssetMetaDocument::Open(types, directory.GetPath(), paths, {}, errors) == nullptr);
}
