#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Formats/SceneFormat.h>
#include <RealityCore/Formats/SceneSection.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace reality::core;

namespace
{

AssetBuffer Build(std::uint32_t magic, const std::vector<AssetId>& dependencies, const std::vector<std::byte>& archive,
                  std::uint16_t version = SceneFormat::kVersion)
{
    AssetContainerWriter writer;
    writer.AddArray(static_cast<std::uint32_t>(SceneSection::Dependencies), 0, 1, dependencies);
    writer.AddArray(static_cast<std::uint32_t>(SceneSection::Archive), 0, 1, archive);
    const std::vector<std::byte> file = writer.Build(magic, version);
    AssetBuffer buffer = AssetBuffer::Allocate(file.size());
    std::ranges::copy(file, buffer.GetBytes().begin());
    return buffer;
}

} // namespace

TEST_CASE("SceneFileView reads the dependencies and the archive of a scene")
{
    const std::vector<std::byte> archive{std::byte{1}, std::byte{2}};
    const AssetBuffer file = Build(SceneFormat::kSceneMagic, {{3}, {9}}, archive);
    SceneView view;
    REQUIRE(SceneView::Open(file.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.GetDependencies().size() == 2);
    CHECK(std::ranges::equal(view.GetArchive(), archive));

    PrefabView prefab;
    CHECK(PrefabView::Open(file.GetBytes(), prefab) == AssetReadResult::WrongFormat);
    CHECK(prefab.GetArchive().empty());
}

TEST_CASE("SceneFileView rejects other versions and broken rules")
{
    const std::vector<std::byte> archive{std::byte{1}};
    PrefabView view;
    CHECK(PrefabView::Open(Build(SceneFormat::kPrefabMagic, {}, archive, 2).GetBytes(), view)
          == AssetReadResult::UnsupportedVersion);
    CHECK(PrefabView::Open(Build(SceneFormat::kPrefabMagic, {{9}, {3}}, archive).GetBytes(), view)
          == AssetReadResult::Corrupt);
    CHECK(PrefabView::Open(Build(SceneFormat::kPrefabMagic, {{0}}, archive).GetBytes(), view)
          == AssetReadResult::Corrupt);
    CHECK(PrefabView::Open(Build(SceneFormat::kPrefabMagic, {{4}}, {}).GetBytes(), view) == AssetReadResult::Corrupt);
    CHECK(PrefabView::Open(Build(SceneFormat::kPrefabMagic, {}, archive).GetBytes(), view)
          == AssetReadResult::Success);
}
