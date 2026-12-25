#include <RealityAssetMeta/AssetIdentityIndex.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

using namespace reality::assetmeta;

TEST_CASE("The index translates current paths and refuses a repeated identity")
{
    AssetIdentityIndex index;
    REQUIRE(index.Add(AssetImporterKind::Model, "Village/Crate.glb", "Props/Crate"));
    REQUIRE(index.Add(AssetImporterKind::Texture, "Village/Wood.png", "Wood"));
    CHECK(index.TranslateCurrentPath("Village/Crate/Planks.rmat") == "Props/Crate/Planks.rmat");
    CHECK(index.TranslateCurrentPath("Village/Crate.rmesh") == "Props/Crate.rmesh");
    CHECK(index.TranslateCurrentPath("Village/Wood_normal.dds") == "Wood_normal.dds");
    CHECK_FALSE(index.TranslateCurrentPath("Village/Wood.rmat"));
    CHECK_FALSE(index.TranslateCurrentPath("village/Crate.rmesh"));
    CHECK_FALSE(index.Add(AssetImporterKind::Model, "Other.glb", "props/crate"));
    CHECK(index.GetSource(AssetImporterKind::Model, "PROPS/CRATE") == "Village/Crate.glb");
    CHECK(index.Add(AssetImporterKind::Texture, "Props/Crate.png", "Props/Crate"));
    CHECK(index.MakeUnique(AssetImporterKind::Model, "Props/Crate.glb") == "Props/Crate#2");
}
