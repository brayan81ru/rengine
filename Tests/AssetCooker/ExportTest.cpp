#include "CookFixture.h"
#include "ScopedTempDirectory.h"
#include "TestImages.h"

#include <Project/DeployedConfig.h>
#include <Project/ExportAudit.h>
#include <Project/ExportCommandLine.h>
#include <Project/ExportOutput.h>
#include <Project/ExportRecordFile.h>
#include <Project/ProjectExporter.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/SceneFormat.h>
#include <RealityCore/Formats/SceneSection.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <ostream> // doctest prints strings.
#include <string>
#include <string_view>
#include <vector>

using namespace reality;
using core::FileSystem;
using cooker::ExportAudit;
using cooker::ExportOutput;
using cooker::ExportRecord;
using cooker::ExportRecordFile;
using cooker::ExportRequest;

namespace
{

namespace fs = std::filesystem;

void Write(const fs::path& file, std::string_view text)
{
    REQUIRE(FileSystem::CreateDirectories(file.parent_path()));
    REQUIRE(FileSystem::WriteText(file, text));
}

void Write(const fs::path& file, const std::vector<std::byte>& bytes)
{
    REQUIRE(FileSystem::CreateDirectories(file.parent_path()));
    REQUIRE(FileSystem::WriteBinary(file, bytes));
}

// A Player package of Windows with a fake executable.
void WritePackage(const fs::path& package, const std::map<std::string, std::string>& files,
                  std::string_view platform = "windows", std::string_view configuration = "Shipping")
{
    std::string ini = "[Player]\nFormatVersion = 1\nPlatform = " + std::string(platform) +
                      "\nConfiguration = " + std::string(configuration) +
                      "\nEngineVersion = " REALITY_ENGINE_VERSION "\nExecutable = Player.exe\n[Files]\n";
    for (const auto& [path, text] : files)
    {
        Write(package / "Files" / path, text);
        ini += path + " = " + std::to_string(text.size()) + "\n";
    }
    Write(package / "Player.ini", ini);
}

struct ExportFixture
{
    ExportFixture()
    {
        Write(Project() / "Project.rproject", "[Project]\nFormatVersion = 1\nName = Demo\n");
        Write(Project() / "ProjectSettings/Engine.ini",
              "; A note.\n[CVars]\nsys.Project.StartupScene = Main.rscene\nsys.Editor.DefaultScene.Sky = a.dds\n");
        Write(Project() / "ProjectSettings/Assets.rcook",
              R"({"version": 1, "profiles": [{"name": "High", "platform": "windows"},)"
              R"( {"name": "Low", "platform": "windows"}], "importers": {"Texture": {"importerVersion": 1,)"
              R"( "profiles": {"Low": {"MaxDimension": 8}}}}})");
        Write(Project() / "Assets/Color.png", TestImages::Png(TestImages::Gradient(32, 32), 32, 32, 4));
        core::AssetContainerWriter scene;
        scene.AddArray(static_cast<std::uint32_t>(core::SceneSection::Dependencies), 0, 1, std::vector<core::AssetId>{});
        scene.AddArray(static_cast<std::uint32_t>(core::SceneSection::Archive), 0, 1, std::vector<std::uint8_t>{1});
        Write(Project() / "Assets/Main.rscene", scene.Build(core::SceneFormat::kSceneMagic, core::SceneFormat::kVersion));
        WritePackage(Package(), {{"Player.exe", "program"}, {"Config/Scalability.ini", "; none\n"}});
    }

    fs::path Project() const { return m_directory.GetPath() / "project"; }
    fs::path Package() const { return m_directory.GetPath() / "package"; }
    fs::path Output(std::string_view profile = "High") const { return Project() / "Builds" / profile; }

    bool Export(const std::string& profile = "High")
    {
        const ExportRequest request{core::ProjectLayout(Project()), profile, Package(), {}, {}};
        cooker::CookReport report;
        m_errors.clear();
        const bool succeeded = cooker::ProjectExporter::Run(request, {}, report, {}).has_value();
        for (const std::string& error : report.GetErrors())
        {
            m_errors += error + "\n";
        }
        CHECK(succeeded == report.GetErrors().empty());
        return succeeded;
    }

    std::map<std::string, std::vector<std::byte>> Read(const fs::path& folder) const
    {
        std::map<std::string, std::vector<std::byte>> files;
        for (const auto& entry : fs::recursive_directory_iterator(folder))
        {
            if (entry.is_regular_file())
            {
                files.emplace(*core::Paths::ToUtf8(entry.path().lexically_relative(folder)),
                              *FileSystem::ReadBinary(entry.path()));
            }
        }
        return files;
    }

    ScopedTempDirectory m_directory;
    std::string m_errors;
};

} // namespace

TEST_CASE("Export: the game folder has the Player, its content and nothing of the development")
{
    ExportFixture fixture;
    REQUIRE_MESSAGE(fixture.Export(), fixture.m_errors);
    const auto first = fixture.Read(fixture.Output());
    for (const char* const file : {"RealityExport.txt", "Demo/Demo.exe", "Demo/Config/Scalability.ini",
                                   "Demo/Game/Project.rproject", "Demo/Game/ProjectSettings/Engine.ini",
                                   "Demo/Game/Cooked/Assets.rmanifest", "Demo/Game/Cooked/Main.rscene",
                                   "Demo/Game/Cooked/Color.dds"})
    {
        CHECK_MESSAGE(first.contains(file), file);
    }
    CHECK(first.size() == 8);
    CHECK(ExportAudit::FindForbidden(fixture.Output() / "Demo").empty());
    const auto config = FileSystem::ReadText(fixture.Output() / "Demo/Game/ProjectSettings/Engine.ini");
    CHECK(config->find("sys.Project.StartupScene") != std::string::npos);
    CHECK(config->find("sys.Editor") == std::string::npos);
    CHECK(config->find("A note") == std::string::npos);

    REQUIRE_MESSAGE(fixture.Export(), fixture.m_errors);
    CHECK(fixture.Read(fixture.Output()) == first);

    REQUIRE_MESSAGE(fixture.Export("Low"), fixture.m_errors);
    CHECK(fixture.Read(fixture.Output("Low")).at("Demo/Game/Cooked/Color.dds").size() <
          first.at("Demo/Game/Cooked/Color.dds").size());
}

TEST_CASE("Export: a failure says why and leaves the previous export as it was")
{
    ExportFixture fixture;
    REQUIRE_MESSAGE(fixture.Export(), fixture.m_errors);
    const auto previous = fixture.Read(fixture.Output());
    const auto fails = [&fixture, &previous](std::string_view reason, const std::string& profile = "High") {
        CHECK_FALSE(fixture.Export(profile));
        CHECK_MESSAGE(fixture.m_errors.find(reason) != std::string::npos, fixture.m_errors);
        CHECK(fixture.Read(fixture.Output()) == previous);
        CHECK_FALSE(fs::exists(fixture.Project() / "Builds/High.reality-new"));
    };
    SUBCASE("a profile that does not exist") { fails("no deployment profile", "Other"); }
    SUBCASE("no startup scene")
    {
        Write(fixture.Project() / "ProjectSettings/Engine.ini", "[CVars]\n");
        fails("no startup scene");
    }
    SUBCASE("a startup scene that is not there")
    {
        Write(fixture.Project() / "ProjectSettings/Engine.ini", "[CVars]\nsys.Project.StartupScene = No.rscene\n");
        fails("is not a scene of the cooked project");
    }
    SUBCASE("no package")
    {
        fs::remove(fixture.Package() / "Player.ini");
        fails("--target PlayerPackage");
    }
    SUBCASE("an incomplete package")
    {
        Write(fixture.Package() / "Files/Player.exe", "half");
        fails("is incomplete");
    }
    SUBCASE("a package of Debug")
    {
        WritePackage(fixture.Package(), {{"Player.exe", "program"}}, "windows", "Debug");
        fails("not of a Shipping build");
    }
    SUBCASE("a package of another platform")
    {
        WritePackage(fixture.Package(), {{"Player.exe", "program"}}, "linux");
        fails("is for linux");
    }
    SUBCASE("a material without its SPIR-V in the package")
    {
        Write(fixture.Project() / "Assets/Red.rmaterial", R"({"shader": "Core_PBR"})");
        fails("has no compiled SPIR-V");
    }
    SUBCASE("a file that someone added to the previous export")
    {
        Write(fixture.Output() / "Demo/save.dat", "progress");
        CHECK_FALSE(fixture.Export());
        CHECK(fixture.m_errors.find("save.dat") != std::string::npos);
        CHECK(*FileSystem::ReadText(fixture.Output() / "Demo/save.dat") == "progress");
    }
}

TEST_CASE("ExportOutput: it only replaces what is of an export")
{
    ExportFixture fixture;
    const core::ProjectLayout project(fixture.Project());
    const fs::path output = fixture.m_directory.GetPath() / "out";
    std::string error;
    SUBCASE("a folder of something else")
    {
        Write(output / "notes.txt", "mine");
        CHECK(ExportOutput::Open(output, project, error) == nullptr);
        CHECK(fs::exists(output / "notes.txt"));
    }
    SUBCASE("the project, a folder that contains it or one inside of it")
    {
        for (const fs::path& folder : {fixture.Project(), fixture.m_directory.GetPath(), fixture.Project() / "Assets",
                                       fixture.Project() / "Library/x", fixture.Project() / "Builds"})
        {
            CHECK(ExportOutput::Open(folder, project, error) == nullptr);
        }
    }
    SUBCASE("an interrupted Commit is undone")
    {
        const ExportRecord record{true, "Demo", "High", "windows", "0.1.0", {"a.txt"}};
        fs::path old = output;
        old += ".reality-old";
        Write(old / "a.txt", "previous");
        Write(old / "RealityExport.txt", ExportRecordFile::Write(record));
        const auto opened = ExportOutput::Open(output, project, error);
        REQUIRE_MESSAGE(opened != nullptr, error);
        CHECK(fs::exists(output / "a.txt"));
        CHECK_FALSE(fs::exists(old));
    }
    SUBCASE("a record that leaves its folder is not read")
    {
        for (const char* const path : {"../a", "/a", "C:/a", "a/../../b", "a\\b"})
        {
            CHECK_FALSE(ExportRecordFile::Read(ExportRecordFile::Write({true, "D", "P", "windows", "1", {path}})));
        }
        CHECK(ExportRecordFile::Read(ExportRecordFile::Write({true, "D", "P", "windows", "1", {"a/b"}})));
    }
}

TEST_CASE("ExportAudit: it names what must not be distributed")
{
    const ScopedTempDirectory directory;
    std::vector<std::string> forbidden{"a.rmeta", "b.RIMPORT", "Assets.rcook", "Tags.txt", "Pipelines.txt", "m.glb",
                                       "i.png", "f.ttf", "s.hlsl", "p.pdb", "x.rmaterial", "Pipelines-1234.cache",
                                       "Shaders/Test/t.spv"};
    for (const std::string& file : forbidden)
    {
        Write(directory.GetPath() / file, "x");
    }
    Write(directory.GetPath() / "Cooked/Pipelines.rpipelines", "x");
    Write(directory.GetPath() / "Cooked/t.dds", "x");
    std::ranges::sort(forbidden);
    CHECK(ExportAudit::FindForbidden(directory.GetPath()) == forbidden);
}
