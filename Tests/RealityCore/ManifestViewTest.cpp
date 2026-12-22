#include "TestAssets.h"

#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Assets/ManifestView.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <algorithm>
#include <utility>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;

AssetReadResult Open(const std::vector<std::byte>& file)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(file);
    ManifestView view;
    return ManifestView::Open(buffer.GetBytes(), view);
}

AssetReadResult With(void (*change)(TestManifest&))
{
    TestManifest manifest(TestManifest::SampleAssets());
    change(manifest);
    return Open(manifest.Build());
}

// An entry with dependencies, that has at least one.
ManifestEntry& Dependent(TestManifest& manifest)
{
    return *std::find_if(manifest.entries.begin(), manifest.entries.end(),
                         [](const ManifestEntry& entry) { return entry.m_dependencyCount != 0; });
}

AssetReadResult WithPath(std::string_view path)
{
    return Open(TestManifest({{std::string(path), AssetType::Texture, TestTexture::Sample(), {}}}).Build());
}

} // namespace

TEST_CASE("ManifestView: lists the assets and their dependencies")
{
    const AssetBuffer buffer = AssetImage::ToBuffer(TestManifest(TestManifest::SampleAssets()).Build());
    ManifestView view;
    REQUIRE(ManifestView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.GetEntries().size() == 3);
    const ManifestEntry* const mesh = view.Find(AssetId::FromPath("Props/Box.rmesh"));
    REQUIRE(mesh != nullptr);
    CHECK(mesh->m_type == AssetType::Mesh);
    CHECK(view.GetPath(*mesh) == "Props/Box.rmesh");
    REQUIRE(view.GetDependencies(*mesh).size() == 1);
    CHECK(view.GetDependencies(*mesh)[0] == AssetId::FromPath("Props/Box/Painted.rmat"));
    CHECK(view.Find(AssetId::FromPath("Props/Other.rmesh")) == nullptr);
    CHECK(view.Find(AssetId{}) == nullptr);
    CHECK(view.Find(AssetId{~0ull}) == nullptr);
}

TEST_CASE("ManifestView: a path that could leave the root or open a device is rejected")
{
    CHECK(WithPath("Props/Wood.dds") == AssetReadResult::Success);
    for (const char* path : {"../x", "a/../../x", "/etc/passwd", "C:/x", "a\\b.dds", "aux.dds", "a/NUL", "a//b"})
    {
        CAPTURE(path);
        CHECK(WithPath(path) == kCorrupt);
    }
}

TEST_CASE("ManifestView: entries")
{
    CHECK(With([](TestManifest& m) { m.entries[0].m_id.m_value += 1; }) == kCorrupt); // Not the hash.
    CHECK(With([](TestManifest& m) { m.entries[0].m_id = {}; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { std::swap(m.entries[0].m_path, m.entries[1].m_path); }) == kCorrupt);
    CHECK(With([](TestManifest& m) { std::swap(m.entries[0], m.entries[1]); }) == kCorrupt);
    CHECK(With([](TestManifest& m) { m.entries[0].m_fileSize = 0; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { m.entries[0].m_type = AssetType::Unknown; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { m.entries[0].m_type = static_cast<AssetType>(77); }) ==
          AssetReadResult::Success);
    CHECK(With([](TestManifest& m) { m.entries[0].m_path.m_size = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { m.entries[0].m_path = {}; }) == kCorrupt);
}

TEST_CASE("ManifestView: dependencies")
{
    CHECK(With([](TestManifest& m) { Dependent(m).m_dependencyCount = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { Dependent(m).m_firstDependency += 1; }) == kCorrupt);
    CHECK(With([](TestManifest& m) { m.dependencies.push_back(m.entries[0].m_id); }) == kCorrupt); // Not covered.
    CHECK(With([](TestManifest& m) { m.dependencies[0] = AssetId{1234}; }) == kCorrupt); // Not in the manifest.
    CHECK(With([](TestManifest& m) { // Itself.
              m.dependencies[Dependent(m).m_firstDependency] = Dependent(m).m_id;
          }) == kCorrupt);

    // Not in strictly increasing order.
    std::vector<TestManifest::Asset> assets{
        {"a.dds", AssetType::Texture, TestTexture::Sample(), {}},
        {"b.dds", AssetType::Texture, TestTexture::Sample(), {}},
        {"c.rmat", AssetType::Material, TestMaterial().Build(), {"a.dds", "b.dds"}},
    };
    TestManifest manifest(assets);
    CHECK(Open(manifest.Build()) == AssetReadResult::Success);
    std::swap(manifest.dependencies[0], manifest.dependencies[1]);
    CHECK(Open(manifest.Build()) == kCorrupt);
    manifest.dependencies[0] = manifest.dependencies[1];
    CHECK(Open(manifest.Build()) == kCorrupt);
}

TEST_CASE("AssetPath: names of Windows devices")
{
    for (const char* name : {"con", "PRN", "Aux", "nul", "COM1", "com9", "LPT1", "lpt9", "aux.dds", "NUL.tar.gz",
                             "con .dds"})
    {
        CAPTURE(name);
        CHECK(AssetPath::IsReservedName(name));
        CHECK_FALSE(AssetPath::IsValid(std::string("dir/") + name));
    }
    for (const char* name : {"", "co", "cons", "com0", "com10", "lpt", "_aux", "aux_", "a.con", " con"})
    {
        CAPTURE(name);
        CHECK_FALSE(AssetPath::IsReservedName(name));
    }
    CHECK(AssetPath::IsValid("Characters/Hero 2.rmesh"));
    CHECK_FALSE(AssetPath::IsValid(std::string_view("a\0b", 3)));
    CHECK_FALSE(AssetPath::IsValid("\x7F"));
}
