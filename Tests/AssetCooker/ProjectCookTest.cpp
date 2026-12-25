#include "CookFixture.h"
#include "TestImages.h"

#include <Cook/CookCommandLine.h>
#include <Cook/Cooker.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

using reality::core::FileSystem;
using reality::core::Paths;
using reality::cooker::CookCommandLine;
using reality::cooker::Cooker;
using reality::cooker::CookReport;
using reality::cooker::CookRequest;

namespace
{

namespace fs = std::filesystem;

std::string Utf8(const fs::path& path)
{
    return *Paths::ToUtf8(path);
}

std::optional<CookRequest> Parse(const std::vector<std::string>& arguments)
{
    std::string error;
    auto request = CookCommandLine::Parse(arguments, error);
    INFO(error);
    CHECK(request.has_value() == error.empty());
    return request;
}

// A project in the source directory of the fixture, with one texture.
fs::path WriteProject(const CookFixture& fixture)
{
    fixture.Write("Project.rproject", std::string_view("[Project]\nFormatVersion = 1\nName = Test\n"));
    fixture.Write("Assets/Color.png", TestImages::Png(TestImages::Gradient(32, 32), 32, 32, 4));
    fixture.Write("ProjectSettings/Assets.rcook",
                  std::string_view(R"({"version": 1, "profiles": [{"name": "Low Demo", "platform": "linux"}],)"
                                   R"( "importers": {"Texture": {"importerVersion": 1,)"
                                   R"( "profiles": {"Low Demo": {"MaxDimension": 8}}}}})"));
    return fixture.GetSource();
}

bool Cook(const CookRequest& request)
{
    CookReport report;
    const bool succeeded = Cooker::Run(request, {}, report);
    for (const std::string& message : report.GetErrors())
    {
        MESSAGE(message);
    }
    return succeeded;
}

std::vector<std::byte> Read(const fs::path& file)
{
    const auto bytes = FileSystem::ReadBinary(file);
    REQUIRE(bytes.has_value());
    return *bytes;
}

std::size_t CountFiles(const fs::path& directory)
{
    std::size_t count = 0;
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(directory))
    {
        count += entry.is_regular_file() ? 1 : 0;
    }
    return count;
}

} // namespace

TEST_CASE("A project cooks into its library the same bytes as its directories by hand")
{
    CookFixture fixture;
    const fs::path project = WriteProject(fixture);
    const fs::path library = fixture.GetOutput() / "Library";
    const std::size_t sourceCount = CountFiles(project);

    const auto platform = Parse({"--project", Utf8(project), "--library", Utf8(library), "--platform", "linux"});
    const auto profile = Parse({"--project", Utf8(project), "--library", Utf8(library), "--profile", "Low Demo"});
    REQUIRE(platform.has_value());
    REQUIRE(profile.has_value());
    CHECK(platform->outputDirectory == library / "Cooked" / "Platform-linux");
    CHECK(profile->outputDirectory == library / "Cooked" / "Profile-Low+Demo");
    CHECK(profile->indexFile == library / "Index" / "Profile-Low+Demo.json");
    REQUIRE(Cook(*platform));
    REQUIRE(Cook(*profile));
    CHECK(CountFiles(project) == sourceCount); // Nothing is written in the project.

    const fs::path byHand = fixture.GetOutput() / "ByHand";
    const auto manual = Parse({"--source", Utf8(project / "Assets"), "--output", Utf8(byHand), "--platform", "linux"});
    REQUIRE(manual.has_value());
    REQUIRE(Cook(*manual));
    CHECK(Read(byHand / "Color.dds") == Read(platform->outputDirectory / "Color.dds"));
    CHECK(Read(byHand / "Assets.rmanifest") == Read(platform->outputDirectory / "Assets.rmanifest"));
    // The profile of ProjectSettings/Assets.rcook applies.
    CHECK(Read(profile->outputDirectory / "Color.dds").size() < Read(platform->outputDirectory / "Color.dds").size());
}

TEST_CASE("--project rejects what it gives itself, a missing target and what is not a project")
{
    CookFixture fixture;
    const std::string project = Utf8(WriteProject(fixture));
    const std::string other = Utf8(fixture.GetOutput());
    CHECK_FALSE(Parse({"--project", project}));
    CHECK_FALSE(Parse({"--project", project, "--platform", "linux", "--output", other}));
    CHECK_FALSE(Parse({"--project", project, "--profile", "../x"}));
    CHECK_FALSE(Parse({"--project", project, "--platform", "linux", "--library", project + "/Assets/Library"}));
    CHECK_FALSE(Parse({"--project", other, "--platform", "linux"}));
    CHECK_FALSE(Parse({"--source", project, "--output", other, "--library", other}));
    const auto imported = Parse({"--project", project, "--create-metadata"});
    REQUIRE(imported.has_value());
    CHECK(imported->sourceDirectory.filename() == "Assets");
    CHECK(imported->outputDirectory.empty());

    fixture.Write("Project.rproject", std::string_view("[Project]\nFormatVersion = 2\nName = Test\n"));
    CHECK_FALSE(Parse({"--project", project, "--platform", "linux"}));
}
