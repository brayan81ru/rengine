#include "CookFixture.h"

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Formats/SceneFormat.h>
#include <RealityCore/Formats/SceneSection.h>

#include <doctest/doctest.h>

using namespace reality;

namespace
{

// The container alone: the cooker does not look inside of the archive.
std::vector<std::byte> SceneFile(std::uint32_t magic, const std::vector<core::AssetId>& dependencies,
                                 std::uint16_t version = core::SceneFormat::kVersion)
{
    core::AssetContainerWriter writer;
    writer.AddArray(static_cast<std::uint32_t>(core::SceneSection::Dependencies), 0, 1, dependencies);
    writer.AddArray(static_cast<std::uint32_t>(core::SceneSection::Archive), 0, 1,
                    std::vector<std::uint8_t>{1, 2, 3});
    return writer.Build(magic, version);
}

} // namespace

TEST_CASE("Scenes and prefabs are copied as they are, with their dependencies")
{
    CookFixture fixture;
    const auto prefab = SceneFile(core::SceneFormat::kPrefabMagic, {});
    const core::AssetId prefabId = core::AssetId::FromPath("Prefabs/Box.rprefab");
    const auto scene = SceneFile(core::SceneFormat::kSceneMagic, {prefabId});
    fixture.Write("Prefabs/Box.rprefab", prefab);
    fixture.Write("Level.rscene", scene);
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto output = fixture.ReadOutput();
    CHECK(output.at("Level.rscene") == scene);
    CHECK(output.at("Prefabs/Box.rprefab") == prefab);

    core::AssetLoadError error = core::AssetLoadError::None;
    const auto source = core::LooseAssetSource::Open(fixture.GetOutput(), error);
    REQUIRE(source != nullptr);
    const auto info = source->Find(core::AssetId::FromPath("Level.rscene"));
    REQUIRE(info.has_value());
    CHECK(info->m_type == core::AssetType::Scene);
    REQUIRE(info->m_dependencies.size() == 1);
    CHECK(info->m_dependencies[0] == prefabId);
}

TEST_CASE("Scenes that are not valid, or name what is not cooked, fail the run")
{
    CookFixture fixture;
    SUBCASE("missing dependency")
    {
        fixture.Write("Level.rscene", SceneFile(core::SceneFormat::kSceneMagic, {core::AssetId{0x1234}}));
        CHECK_FALSE(fixture.Cook());
        CHECK(fixture.GetErrors().find("Level.rscene: it depends on an asset that is not cooked, with id 1234")
              != std::string::npos);
    }
    SUBCASE("a prefab with the magic of a scene")
    {
        fixture.Write("Box.rprefab", SceneFile(core::SceneFormat::kSceneMagic, {}));
        CHECK_FALSE(fixture.Cook());
    }
    SUBCASE("newer version")
    {
        fixture.Write("Level.rscene", SceneFile(core::SceneFormat::kSceneMagic, {}, 2));
        CHECK_FALSE(fixture.Cook());
        CHECK(fixture.GetErrors().find("newer version") != std::string::npos);
    }
    SUBCASE("not a container")
    {
        fixture.Write("Level.rscene", "nothing");
        CHECK_FALSE(fixture.Cook());
    }
}
