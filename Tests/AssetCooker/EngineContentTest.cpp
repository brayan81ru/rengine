#include "CookFixture.h"
#include "TestImages.h"

#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <vector>

using reality::core::FileSystem;

TEST_CASE("The content of the engine is cooked with a project, and in an export only what it uses")
{
    CookFixture fixture;
    const std::vector<std::byte> image = TestImages::Png(std::vector<std::uint8_t>(64, 128), 4, 4, 4);
    fixture.Write("Textures/Wood.png", image);
    fixture.Write("../Content/Engine/Sky/DefaultSky.png", image);
    fixture.GetOptions().engineContentDirectory = fixture.GetSource().parent_path() / "Content";

    REQUIRE(fixture.Cook());
    CHECK(fixture.ReadOutput().contains("Engine/Sky/DefaultSky.dds"));

    std::filesystem::remove_all(fixture.GetOutput());
    fixture.GetOptions().engineContentOnDemand = true;
    REQUIRE(fixture.Cook());
    CHECK_FALSE(fixture.ReadOutput().contains("Engine/Sky/DefaultSky.dds"));

    // The scene of the template Empty names the default sky and nothing else.
    const auto scene = FileSystem::ReadBinary(std::filesystem::path(REALITY_EMPTY_SCENE));
    REQUIRE(scene.has_value());
    fixture.Write("Scenes/Main.rscene", *scene);
    std::filesystem::remove_all(fixture.GetOutput());
    CAPTURE(fixture.GetErrors());
    REQUIRE(fixture.Cook());
    CHECK(fixture.ReadOutput().contains("Engine/Sky/DefaultSky.dds"));
}
