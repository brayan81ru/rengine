#include "CookFixture.h"
#include "DdsFile.h"
#include "TestImages.h"

#include <Cook/CookSettingsBridge.h>
#include <Cook/CookSettingsCVars.h>
#include <Cook/MetadataCreator.h>

#include <RealityAssetMeta/AssetIndexFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reality;
using cooker::CookReport;
using cooker::MetadataCreator;
using core::FileSystem;
using core::Paths;

namespace
{

constexpr std::string_view kTriangle = "mtllib Tri.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\n"
                                       "usemtl Stone\nf 1/1 2/2 3/3\n";

std::vector<std::byte> Image(int side)
{
    return TestImages::Png(TestImages::Gradient(side, side), side, side, 4);
}

void CreateMetadata(const CookFixture& fixture)
{
    CookReport report;
    REQUIRE(MetadataCreator::Create(fixture.GetSource(), {}, report));
}

std::uint32_t Width(const std::vector<std::byte>& dds)
{
    const DdsFile file(dds);
    REQUIRE(file.GetError().empty());
    return file.GetWidth();
}

void Move(const CookFixture& fixture, std::string_view from, std::string_view to)
{
    const std::filesystem::path target = fixture.GetSource() / *Paths::FromUtf8(to);
    REQUIRE(FileSystem::CreateDirectories(target.parent_path()));
    std::filesystem::rename(fixture.GetSource() / *Paths::FromUtf8(from), target);
}

} // namespace

TEST_CASE("The default settings of the metadata are those of the CVars of the cooker")
{
    using assetmeta::AssetImporterKind;
    const cooker::CookSettings run = cooker::CookSettingsCVars::Read();
    for (const AssetImporterKind kind :
         {AssetImporterKind::Model, AssetImporterKind::Texture, AssetImporterKind::Font, AssetImporterKind::Scene})
    {
        CHECK(cooker::CookSettingsBridge::FromRun(kind, run) == assetmeta::AssetMetaTypes::MakeCookSettings(kind));
    }
}

TEST_CASE("Sources moved with their .rmeta cook the same bytes, and texts find them by either path")
{
    CookFixture fixture;
    fixture.Write("Props/Tri.obj", kTriangle);
    fixture.Write("Props/Tri.mtl", std::string_view("newmtl Stone\nKd 0.2 0.4 0.6\nmap_Kd Wood.png\n"));
    fixture.Write("Props/Wood.png", Image(8));
    fixture.Write("Materials/Gold.rmaterial",
                  std::string_view(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "Props/Wood.dds"}})"));
    fixture.Write("Materials/Worn.rmatinst", std::string_view(R"({"parent": "Materials/Gold.rmat"})"));
    CreateMetadata(fixture);
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto before = fixture.ReadOutput();

    for (const char* name : {"Tri.obj", "Tri.obj.rmeta", "Tri.mtl", "Wood.png", "Wood.png.rmeta"})
    {
        Move(fixture, std::string("Props/") + name, std::string("Village/") + name);
    }
    for (const char* name : {"Gold.rmaterial", "Gold.rmaterial.rmeta"})
    {
        Move(fixture, std::string("Materials/") + name, std::string("Village/") + name);
    }
    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(fixture.ReadOutput() == before);

    // Written with the current places.
    fixture.Write("Village/Gold.rmaterial",
                  std::string_view(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "Village/Wood.dds"}})"));
    fixture.Write("Materials/Worn.rmatinst", std::string_view(R"({"parent": "Village/Gold.rmat"})"));
    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(fixture.ReadOutput() == before);

    // A copy made with its .rmeta.
    fixture.Write("Copy/Wood.png", Image(8));
    std::filesystem::copy_file(fixture.GetSource() / "Village/Wood.png.rmeta",
                               fixture.GetSource() / "Copy/Wood.png.rmeta");
    CHECK_FALSE(fixture.Cook());
    for (const char* text : {"Copy/Wood.png", "Village/Wood.png", "identity"})
    {
        CHECK(fixture.GetErrors().find(text) != std::string::npos);
    }
}

TEST_CASE("A deployment profile cooks each texture at its size, with no metadata in the output")
{
    CookFixture fixture;
    fixture.Write("A.png", Image(32));
    fixture.Write("B.png", Image(32));
    fixture.Write("A.png.rmeta", std::string_view(
        R"({"version": 1, "identity": "A", "importer": "Texture", "importerVersion": 1,)"
        R"( "cook": {"MaxDimension": 16}})"));
    fixture.Write("B.png.rmeta", std::string_view(
        R"({"version": 1, "identity": "B", "importer": "Texture", "importerVersion": 1,)"
        R"( "platforms": {"linux": {"MaxDimension": 2}}, "profiles": {"Demo": {"MaxDimension": 4}}})"));
    fixture.Write("Assets.rcook", std::string_view(
        R"({"version": 1, "profiles": [{"name": "Demo", "platform": "linux"}],)"
        R"( "importers": {"Texture": {"importerVersion": 1, "profiles": {"Demo": {"MaxDimension": 8}}}}})"));
    const auto widths = [&fixture] {
        std::filesystem::remove_all(fixture.GetOutput());
        REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
        const auto output = fixture.ReadOutput();
        CHECK(output.size() == 3); // Two textures and the manifest.
        return std::pair(Width(output.at("A.dds")), Width(output.at("B.dds")));
    };
    CHECK(widths() == std::pair(16u, 32u)); // Without target, only what is common to all.
    fixture.GetOptions().platform = assetmeta::CookPlatform::Linux;
    CHECK(widths() == std::pair(16u, 2u));

    fixture.GetOptions().platform.reset();
    fixture.GetOptions().profile = "Demo";
    fixture.GetOptions().indexFile = fixture.GetSource().parent_path() / "Index.json";
    CHECK(widths() == std::pair(8u, 4u)); // The profile caps the 16 of A.

    const auto text = FileSystem::ReadText(fixture.GetOptions().indexFile);
    REQUIRE(text);
    std::vector<std::string> errors;
    const auto index = assetmeta::AssetIndexFile::Read(*text, errors);
    REQUIRE(index);
    REQUIRE(index->size() == 2);
    CHECK((*index)[1].m_sourcePath == "B.png");
    CHECK((*index)[1].m_outputs == std::vector<std::string>{"B.dds"});

    fixture.GetOptions().indexFile = fixture.GetOutput() / "Index.json";
    CHECK_FALSE(fixture.Cook());
    fixture.GetOptions().indexFile.clear();
    fixture.GetOptions().profile = "demo";
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("no deployment profile") != std::string::npos);
}
