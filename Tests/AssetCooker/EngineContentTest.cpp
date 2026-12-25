#include "CookFixture.h"
#include "TestImages.h"

#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Formats/EngineContent.h>
#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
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

TEST_CASE("A mesh without material depends on the grid of the engine, which only then is exported")
{
    using namespace reality::core;
    CookFixture fixture;
    fixture.Write("Textures/Wood.png", TestImages::Png(std::vector<std::uint8_t>(64, 128), 4, 4, 4));
    const std::filesystem::path content(REALITY_ENGINE_CONTENT);
    fixture.GetOptions().engineContentDirectory = content;
    fixture.GetOptions().engineContentOnDemand = true;
    const std::string material(EngineContent::kDefaultMaterialPath);
    REQUIRE(fixture.Cook());
    CHECK_FALSE(fixture.ReadOutput().contains(material));

    fixture.Write("Plain.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\nf 1/1/1 2/1/1 3/1/1\n");
    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE(fixture.Cook());
    CAPTURE(fixture.GetErrors());
    const auto output = fixture.ReadOutput();
    CHECK(output.contains(material));
    CHECK(output.contains("Engine/Textures/DefaultGrid.dds"));
    CHECK_FALSE(output.contains("Engine/Sky/DefaultSky.dds"));
    CHECK_FALSE(output.contains("Engine/Preview/Ground12.rmesh"));
    CHECK_FALSE(output.contains("Plain/DefaultMaterial.rmat"));

    AssetLoadError error = AssetLoadError::None;
    const auto source = LooseAssetSource::Open(fixture.GetOutput(), error);
    REQUIRE(source);
    const auto mesh = source->Find(AssetId::FromPath("Plain.rmesh"));
    REQUIRE(mesh);
    CHECK(std::ranges::count(mesh->m_dependencies, EngineContent::kDefaultMaterial) == 1);
    CHECK(source->Find(EngineContent::kDefaultMaterial)->m_dependencies.size() == 1);
}
