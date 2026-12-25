#include "CookFixture.h"
#include "TestImages.h"
#include "TestModels.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using namespace reality;
using core::FileSystem;
using core::Paths;

namespace
{

std::vector<std::byte> Image()
{
    return TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4);
}

std::string Meta(std::string_view identity, std::string_view importer, std::string_view rest)
{
    return R"({"version": 1, "identity": ")" + std::string(identity) + R"(", "importer": ")" + std::string(importer) +
           R"(", "importerVersion": 1)" + std::string(rest) + "}";
}

} // namespace

TEST_CASE("The cache gives the same bytes and cooks again only what a change reaches")
{
    CookFixture fixture;
    fixture.Write("Grid.glb", TestModels::Grid());
    fixture.Write("A.png", Image());
    fixture.Write("B.png", Image());
    const auto font = FileSystem::ReadBinary(*Paths::FromUtf8(REALITY_SANDBOX_FONTS) / "DroidSansMono.ttf");
    REQUIRE(font);
    fixture.Write("Mono.ttf", *font);
    fixture.Write("Mono.ttf.rmeta", std::string_view(Meta("Mono", "Font", R"(, "cook": {"Characters": "41-43"})")));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto without = fixture.ReadOutput();

    const std::filesystem::path cache = fixture.GetSource().parent_path() / "cache";
    fixture.GetOptions().cacheDirectory = cache;
    fixture.GetOptions().platform = assetmeta::CookPlatform::Windows;
    // Cooks and gives how many results had to be made.
    const auto cooked = [&fixture] {
        std::filesystem::remove_all(fixture.GetOutput());
        REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
        return fixture.GetReport().GetCookedCount();
    };
    CHECK(cooked() == 5); // The mesh, two textures, the font and its atlas.
    CHECK(fixture.ReadOutput() == without);
    CHECK(cooked() == 0);
    CHECK(fixture.GetReport().GetReusedCount() == 5);
    CHECK(fixture.ReadOutput() == without);

    // A setting reaches its asset; one of another platform, none.
    fixture.Write("A.png.rmeta", std::string_view(
        Meta("A", "Texture", R"(, "platforms": {"macos": {"MaxDimension": 4}})")));
    CHECK(cooked() == 0);
    fixture.Write("A.png.rmeta", std::string_view(Meta("A", "Texture", R"(, "cook": {"MaxDimension": 4})")));
    CHECK(cooked() == 1);
    fixture.Write("Grid.glb.rmeta", std::string_view(Meta("Grid", "Model", R"(, "cook": {"LodCount": 2})")));
    CHECK(cooked() == 1);

    // The use of a texture: a material reads it as data.
    fixture.Write("M.rmaterial",
                  std::string_view(R"({"shader": "Core_PBR", "textures": {"OcclusionTexture": "B.dds"}})"));
    CHECK(cooked() == 1);

    // A damaged entry, and no entries.
    for (const auto& entry : std::filesystem::directory_iterator(cache))
    {
        auto bytes = FileSystem::ReadBinary(entry.path());
        REQUIRE(bytes);
        (*bytes)[bytes->size() / 2] ^= std::byte{1};
        REQUIRE(FileSystem::WriteBinary(entry.path(), *bytes));
    }
    const auto before = fixture.ReadOutput();
    CHECK(cooked() == 5);
    CHECK(fixture.ReadOutput() == before);
    std::filesystem::remove_all(cache);
    CHECK(cooked() == 5);
    CHECK(fixture.ReadOutput() == before);
}
