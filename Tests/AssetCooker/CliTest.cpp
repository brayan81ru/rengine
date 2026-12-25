#include "CookFixture.h"
#include "TestModels.h"

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>

#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <vector>

using reality::core::Paths;
using reality::core::PlatformProcess;
using reality::core::ProcessResult;
using reality::core::ProcessStatus;

namespace
{

ProcessResult Run(const std::vector<std::string>& arguments)
{
    const ProcessResult result = PlatformProcess::Run(*Paths::FromUtf8(REALITY_COOKER_EXECUTABLE), arguments,
                                                      std::chrono::minutes(2));
    INFO(result.output);
    REQUIRE(result.status == ProcessStatus::Exited);
    return result;
}

std::string Utf8(const std::filesystem::path& path)
{
    return *Paths::ToUtf8(path);
}

} // namespace

TEST_CASE("The command line tool cooks a directory, and twice the same bytes")
{
    // The temporary directory has spaces and non ASCII characters.
    CookFixture first;
    CookFixture second;
    for (const CookFixture* fixture : {&first, &second})
    {
        fixture->Write("Grid.glb", TestModels::Grid());
        const ProcessResult result = Run({"--source", Utf8(fixture->GetSource()), "--output",
                                          Utf8(fixture->GetOutput()), "--cvar", "sys.Cooker.Mesh.LodCount=2"});
        INFO(result.output);
        CHECK(result.exitCode == 0);
    }
    CHECK(first.ReadOutput().size() == 4);
    CHECK(first.ReadOutput() == second.ReadOutput());
}

TEST_CASE("The command line tool imports models without cooking")
{
    CookFixture fixture;
    fixture.Write("Grid.glb", TestModels::Grid());
    const std::string source = Utf8(fixture.GetSource());
    const ProcessResult imported = Run({"--source", source, "--import", "Grid.glb"});
    INFO(imported.output);
    CHECK(imported.exitCode == 0);
    CHECK(imported.output.find("wrote Grid.glb.rmeta") != std::string::npos);
    CHECK(std::filesystem::is_regular_file(fixture.GetSource() / "Grid.glb.rmeta"));
    CHECK(fixture.ReadOutput().empty());

    CHECK(Run({"--source", source, "--import", "Missing.glb"}).exitCode == 1);
    CHECK(Run({"--source", source, "--import"}).exitCode == 2);
    CHECK(Run({"--source", source, "--import", "Grid.glb", "--output", Utf8(fixture.GetOutput())}).exitCode == 2);
}

TEST_CASE("The command line tool reports failures with its exit code")
{
    CookFixture fixture;
    fixture.Write("Bad.glb", "not a model");
    const ProcessResult failed =
        Run({"--source", Utf8(fixture.GetSource()), "--output", Utf8(fixture.GetOutput())});
    CHECK(failed.exitCode == 1);
    CHECK(failed.output.find("error: Bad.glb: not a GLB file") != std::string::npos);

    CHECK(Run({}).exitCode == 2);
    CHECK(Run({"--source"}).exitCode == 2);
    CHECK(Run({"--frobnicate"}).exitCode == 2);
    CHECK(Run({"--help"}).exitCode == 0);
    const std::vector<std::string> paths = {"--source", Utf8(fixture.GetSource()), "--output",
                                            Utf8(fixture.GetOutput())};
    const auto with = [&paths](std::initializer_list<const char*> more) {
        std::vector<std::string> arguments = paths;
        arguments.insert(arguments.end(), more.begin(), more.end());
        return Run(arguments).exitCode;
    };
    CHECK(with({"--platform", "amiga"}) == 2);
    CHECK(with({"--platform", "linux", "--profile", "Demo"}) == 2);
    CHECK(with({"--create-metadata"}) == 2);
}
